#include "engine.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <stdexcept>

#include "effects.hpp"
#include "platform.hpp"

using namespace Gdiplus;

namespace pcs {

namespace {
typedef long(WINAPI* DwmFlushFn)();
const wchar_t* kToolNames[] = {L"Pen", L"Highlighter", L"Arrow", L"Rectangle", L"Ellipse"};
constexpr size_t kMaxRippleSprites = 10;
inline int RoundI(double v) { return static_cast<int>(std::lround(v)); }
}  // namespace

// ---------------------------------------------------------------- thread-safe API
bool Engine::Start(HINSTANCE inst) {
  if (thread_.joinable()) return true;
  inst_ = inst;
  quit_ = false;
  initOk_ = false;
  wake_ = CreateEventW(nullptr, FALSE, FALSE, nullptr);
  ready_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
  thread_ = std::thread([this] { Run(); });
  WaitForSingleObject(ready_, 5000);
  CloseHandle(ready_);
  ready_ = nullptr;
  return initOk_;
}

void Engine::Stop() {
  if (!thread_.joinable()) return;
  quit_ = true;
  if (wake_) SetEvent(wake_);
  thread_.join();
  if (wake_) { CloseHandle(wake_); wake_ = nullptr; }
}

void Engine::SetSettings(const Settings& s) {
  {
    std::lock_guard<std::mutex> lk(mu_);
    pendingS_ = s;
    hasPendingS_ = true;
  }
  if (wake_) SetEvent(wake_);
}

void Engine::SetState(bool master, bool panic, bool drawMode) {
  {
    std::lock_guard<std::mutex> lk(mu_);
    pMaster_ = master;
    pPanic_ = panic;
    pDraw_ = drawMode;
    hasPendingState_ = true;
  }
  if (wake_) SetEvent(wake_);
}

void Engine::PostInput(const InputEvent& e) {
  {
    std::lock_guard<std::mutex> lk(mu_);
    if (inq_.size() < 512) inq_.push_back(e);
  }
  if (wake_) SetEvent(wake_);
}

void Engine::Post(Cmd c) {
  {
    std::lock_guard<std::mutex> lk(mu_);
    cmdq_.push_back(c);
  }
  if (wake_) SetEvent(wake_);
}

ClickCounter Engine::counter() const {
  std::lock_guard<std::mutex> lk(cmu_);
  return counterSnap_;
}

void Engine::PublishCounter() {
  std::lock_guard<std::mutex> lk(cmu_);
  counterSnap_ = counter_;
}

// ---------------------------------------------------------------- thread
void Engine::Run() {
  SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
  try {
    Init();
    initOk_ = true;
  } catch (const std::exception& e) {
    plat::Log("engine init failed: %s", e.what());
  } catch (...) {
    plat::Log("engine init failed");
  }
  SetEvent(ready_);
  if (!initOk_) { Shutdown(); return; }
  double last = plat::NowSec();
  while (!quit_) {
    PumpMessages();
    if (quit_) break;
    bool animating = false;
    try {
      Mailbox();
      const double now = plat::NowSec();
      const double dt = (std::min)(0.25, now - last);
      last = now;
      animating = Step(now, dt);
      renderCost_ = plat::NowSec() - now;
    } catch (const std::exception& e) {
      plat::Log("engine exception: %s", e.what());
    } catch (...) {
      plat::Log("engine exception");
    }
    if (animating) Pace();
    else WaitForSingleObject(wake_, 8);  // idle: poll the cursor ~120x/s at negligible cost, wake instantly on events
  }
  Shutdown();
}

void Engine::PumpMessages() {
  MSG m;
  while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
    if (m.message == WM_QUIT) { quit_ = true; return; }
    TranslateMessage(&m);
    DispatchMessageW(&m);
  }
}

void Engine::Init() {
  HMODULE dwm = LoadLibraryW(L"dwmapi.dll");
  if (dwm) dwmFlush_ = reinterpret_cast<void*>(GetProcAddress(dwm, "DwmFlush"));
  if (!hl_.Create(inst_) || !trailS_.Create(inst_) || !hole_.Create(inst_) || !zoomS_.Create(inst_) || !keysS_.Create(inst_) ||
      !counterS_.Create(inst_) || !hintS_.Create(inst_))
    throw std::runtime_error("could not create overlay windows");
  for (auto& b : band_)
    if (!b.Create(inst_)) throw std::runtime_error("could not create dimming windows");
  RebuildMonitors();
  lastFrame_ = plat::NowSec();
  plat::Log("render engine started (vsync pacing: %s)", dwmFlush_ ? "DwmFlush" : "timer");
}

void Engine::Shutdown() {
  HideAll();
  ov_.clear();
  rip_.clear();
  hl_.Destroy(); trailS_.Destroy(); hole_.Destroy(); zoomS_.Destroy(); keysS_.Destroy(); counterS_.Destroy(); hintS_.Destroy();
  for (auto& b : band_) b.Destroy();
  FreeCapture();
  MSG m;
  while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {}
}

void Engine::Pace() {
  // 1) wait for the next compositor pass so we sample the cursor right after a refresh (lowest latency, no wasted frames)
  if (dwmFlush_) reinterpret_cast<DwmFlushFn>(dwmFlush_)();
  // 2) never exceed the configured maximum frame rate (also the fallback when DwmFlush returns immediately)
  const double minDt = 1.0 / (std::max)(20, s_.maxFps);
  for (;;) {
    const double now = plat::NowSec();
    if (now - lastFrame_ >= minDt * 0.85) { 
      const double iv = now - lastFrame_;
      lastFrame_ = now;
      if (iv < 0.1) avgInterval_ += (iv - avgInterval_) * 0.1;
      ++fpsCount_;
      if (now - lastFpsT_ >= 1.0) { fps_ = fpsCount_ / (now - lastFpsT_); fpsCount_ = 0; lastFpsT_ = now; frameMs_ = renderCost_ * 1000.0; }
      break;
    }
    Sleep(1);
  }
}

void Engine::RebuildMonitors() {
  struct Ctx { std::vector<RectI> rects; } ctx;
  EnumDisplayMonitors(nullptr, nullptr,
                      [](HMONITOR, HDC, LPRECT r, LPARAM p) -> BOOL {
                        reinterpret_cast<Ctx*>(p)->rects.push_back({static_cast<int>(r->left), static_cast<int>(r->top), static_cast<int>(r->right), static_cast<int>(r->bottom)});
                        return TRUE;
                      },
                      reinterpret_cast<LPARAM>(&ctx));
  ov_.clear();
  mons_.clear();
  virt_ = RectI{};
  for (const auto& r : ctx.rects) {
    std::unique_ptr<Overlay> o(new Overlay());
    if (!o->Create(inst_, r)) { plat::Log("annotation layer creation failed for a monitor"); continue; }
    o->SetMouseCallback([this](UINT m, int x, int y) { OnDrawMouse(m, x, y); });
    o->SetInteractive(draw_);
    mons_.push_back(r);
    virt_ = Union(virt_, r);
    ov_.push_back(std::move(o));
  }
  monCount_ = static_cast<int>(mons_.size());
  haveCursor_ = false;
  dirty_ = true;
  plat::Log("render engine: %zu monitor(s)", mons_.size());
}

int Engine::MonitorAt(int x, int y) const {
  for (size_t i = 0; i < mons_.size(); ++i)
    if (mons_[i].contains(x, y)) return static_cast<int>(i);
  return 0;
}

// ---------------------------------------------------------------- mailbox
void Engine::Mailbox() {
  Settings ns;
  bool haveS = false, haveState = false, mst = true, pan = false, drw = false;
  std::vector<InputEvent> in;
  std::vector<Cmd> cmds;
  {
    std::lock_guard<std::mutex> lk(mu_);
    if (hasPendingS_) { ns = pendingS_; haveS = true; hasPendingS_ = false; }
    if (hasPendingState_) { mst = pMaster_; pan = pPanic_; drw = pDraw_; haveState = true; hasPendingState_ = false; }
    in.swap(inq_);
    cmds.swap(cmdq_);
  }
  if (haveS) { s_ = ns; ++sv_; dirty_ = true; }
  if (haveState) {
    const bool wasDraw = draw_;
    master_ = mst; panic_ = pan; draw_ = drw;
    if (wasDraw && !draw_ && ann_.drawing()) ann_.End(plat::NowSec());
    for (auto& o : ov_) o->SetInteractive(draw_);
    if (!master_ || panic_) { ripples_.Clear(); trail_.Clear(); keys_.Clear(); l_ = r_ = m_ = false; }
    dirty_ = true;
  }
  for (Cmd c : cmds) {
    switch (c) {
      case Cmd::UndoStroke: ann_.Undo(); break;
      case Cmd::ClearStrokes: ann_.Clear(); break;
      case Cmd::ResetCounter: counter_.Reset(); ++counterVer_; PublishCounter(); break;
      case Cmd::ClearTransient: ripples_.Clear(); trail_.Clear(); keys_.Clear(); break;
      case Cmd::RebuildMonitors: RebuildMonitors(); break;
    }
    dirty_ = true;
  }
  if (!in.empty() && master_ && !panic_) {
    for (const auto& e : in) {
      switch (e.kind) {
        case InputEvent::MouseDown:
          lastActivity_ = e.t;
          if (e.button == Button::Left) l_ = true; else if (e.button == Button::Right) r_ = true; else m_ = true;
          if (!draw_) {
            if (s_.rpEnabled) ripples_.Add(e.x, e.y, e.button, e.t);
            counter_.OnClick(e.button, e.t, e.x, e.y, GetDoubleClickTime() / 1000.0);
            ++counterVer_;
          }
          break;
        case InputEvent::MouseUp:
          if (e.button == Button::Left) l_ = false; else if (e.button == Button::Right) r_ = false; else m_ = false;
          break;
        case InputEvent::Key:
          if (s_.kvEnabled) keys_.Add(e.label, e.t, static_cast<size_t>(s_.kvMaxItems));
          break;
      }
    }
    PublishCounter();
    dirty_ = true;
  }
}

// ---------------------------------------------------------------- one frame
bool Engine::Step(double now, double dt) {
  const bool master = master_ && !panic_;
  if (!master) {
    if (!hidden_) { HideAll(); hidden_ = true; }
    dirty_ = false;
    return false;
  }
  if (hidden_) { hidden_ = false; dirty_ = true; haveCursor_ = false; }

  POINT pt;
  if (!GetCursorPos(&pt)) return false;
  const PointF cur{static_cast<double>(pt.x), static_cast<double>(pt.y)};
  const bool moved = !haveCursor_ || std::fabs(cur.x - lastCur_.x) > 0.01 || std::fabs(cur.y - lastCur_.y) > 0.01;
  if (!haveCursor_) { smooth_ = cur; pred_.Reset(); }
  haveCursor_ = true;
  lastCur_ = cur;
  rawCur_ = cur;
  pred_.Update(cur.x, cur.y, now);
  const PointF target = s_.hlPredict ? pred_.Predict(Clamp(avgInterval_, 0.004, 0.025)) : cur;
  const PointF prevSmooth = smooth_;
  smooth_ = SmoothFollow(smooth_, target, dt, s_.hlSmoothing);
  const bool smoothMoving = std::fabs(smooth_.x - prevSmooth.x) > 0.01 || std::fabs(smooth_.y - prevSmooth.y) > 0.01 ||
                            std::fabs(smooth_.x - target.x) > 0.3 || std::fabs(smooth_.y - target.y) > 0.3;
  cursorMon_ = MonitorAt(pt.x, pt.y);

  // Safety net: if a button-up event was lost (hook timeout), release the held state.
  if (l_ && GetSystemMetrics(SM_SWAPBUTTON) == 0 && !(GetAsyncKeyState(VK_LBUTTON) & 0x8000)) l_ = false;
  if (r_ && GetSystemMetrics(SM_SWAPBUTTON) == 0 && !(GetAsyncKeyState(VK_RBUTTON) & 0x8000)) r_ = false;
  if (m_ && !(GetAsyncKeyState(VK_MBUTTON) & 0x8000)) m_ = false;

  if (moved || l_ || r_ || m_ || dirty_) lastActivity_ = now;
  if (s_.trEnabled && moved) trail_.Add(cur.x, cur.y, now);
  ripples_.Prune(now, fx::RippleDurationSec(s_));
  trail_.Prune(now, fx::TrailLifeSec(s_));
  keys_.Prune(now, s_.kvDurationMs / 1000.0);
  if (ann_.PruneFaded(now, s_.dwFadeSeconds)) dirty_ = true;

  const double idle = now - lastActivity_;
  fade_ = IdleFade(idle, s_.hlIdleHideSec);
  const bool idleFading = s_.hlIdleHideSec > 0 && idle >= s_.hlIdleHideSec && idle <= s_.hlIdleHideSec + 0.8;
  const bool pulsing = s_.hlEnabled && fade_ > 0.003 && ((s_.hlPulse && !l_ && !r_ && !m_) || s_.hlStyle == static_cast<int>(HighlightStyle::Dashed));
  const bool annFading = s_.dwFadeSeconds > 0 && !ann_.empty();
  const bool need = dirty_ || moved || smoothMoving || !ripples_.empty() || !trail_.empty() || !keys_.empty() || pulsing ||
                    s_.zmEnabled || annFading || idleFading || ann_.drawing();
  const bool render = need || prevNeed_;
  prevNeed_ = need;

  if (render) {
    UpdateAnnotations(now);
    UpdateSpotlight();
    UpdateTrail(now);
    UpdateRipples(now);
    UpdateHighlight(now);
    UpdateZoom();
    UpdateHud(now);
    dirty_ = false;
  }
  if (now - lastRaise_ > 2.0) {  // other topmost windows (taskbar, other tools) can steal the top slot
    lastRaise_ = now;
    RaiseAll();
  }
  return need;
}

void Engine::HideAll() {
  hl_.Hide(); trailS_.Hide(); hole_.Hide(); zoomS_.Hide(); keysS_.Hide(); counterS_.Hide(); hintS_.Hide();
  for (auto& r : rip_) r->Hide();
  for (auto& b : band_) { if (b.hwnd()) ShowWindow(b.hwnd(), SW_HIDE); b.shown = false; }
  for (auto& o : ov_) o->Show(false);
  hlSig_ = holeSig_ = counterSig_ = hintSig_ = 0;
}

void Engine::RaiseAll() {
  // Bottom to top: dimming, annotations, trail, ripples, highlight, lens, HUD.
  for (auto& b : band_) b.Raise();
  hole_.Raise();
  for (auto& o : ov_) o->RaiseTopmost();
  trailS_.Raise();
  for (auto& r : rip_) r->Raise();
  hl_.Raise(); zoomS_.Raise(); keysS_.Raise(); counterS_.Raise(); hintS_.Raise();
}

// ---------------------------------------------------------------- effects
void Engine::UpdateHighlight(double now) {
  if (!s_.hlEnabled || fade_ <= 0.003) { hl_.Hide(); hlSig_ = 0; return; }
  const int cx = RoundI(smooth_.x), cy = RoundI(smooth_.y);
  const int half = static_cast<int>(std::ceil(s_.hlRadius * 1.1 + s_.hlThickness + 26));
  const RectI rc{cx - half, cy - half, cx + half, cy + half};
  const bool pressed = s_.rpHoldRing && (l_ || r_ || m_);
  const bool animated = (s_.hlPulse && !pressed) || s_.hlStyle == static_cast<int>(HighlightStyle::Dashed);
  const unsigned long long sig = (sv_ * 1315423911ull) ^ (static_cast<unsigned long long>(l_) << 1) ^ (static_cast<unsigned long long>(r_) << 2) ^
                                 (static_cast<unsigned long long>(m_) << 3) ^ (static_cast<unsigned long long>(fade_ * 64.0) << 8) ^
                                 (static_cast<unsigned long long>(half) << 20);
  if (animated || sig != hlSig_ || !hl_.visible()) {
    if (Graphics* g = hl_.Begin(rc)) {
      fx::DrawHighlight(*g, s_, cx, cy, now, l_, r_, m_, fade_);
      hl_.Commit();
      hlSig_ = sig;
    }
  } else {
    hl_.MoveTo(rc.l, rc.t);  // content unchanged: just translate the window (what makes it smooth)
  }
}

void Engine::UpdateRipples(double now) {
  size_t used = 0;
  if (s_.rpEnabled) {
    const auto& items = ripples_.items();
    const RectI area = EffectArea();
    for (size_t i = items.size(); i-- > 0 && used < kMaxRippleSprites;) {
      const Ripple& r = items[i];
      if (s_.monitorMode != static_cast<int>(MonitorMode::All) && !area.contains(static_cast<int>(r.x), static_cast<int>(r.y))) continue;
      if (RippleSet::Progress(r, now, fx::RippleDurationSec(s_)) >= 1.0) continue;
      while (rip_.size() <= used) {
        std::unique_ptr<Sprite> sp(new Sprite());
        if (!sp->Create(inst_)) return;
        rip_.push_back(std::move(sp));
      }
      if (Graphics* g = rip_[used]->Begin(fx::RippleBounds(s_, r))) {
        fx::DrawRipple(*g, s_, r, now);
        rip_[used]->Commit();
        ++used;
      }
    }
  }
  for (size_t i = used; i < rip_.size(); ++i) rip_[i]->Hide();
}

void Engine::UpdateTrail(double now) {
  if (!s_.trEnabled || trail_.points().size() < 2) { trailS_.Hide(); return; }
  const RectI b = Intersect(fx::TrailBounds(s_, trail_), EffectArea());
  if (b.empty()) { trailS_.Hide(); return; }
  if (Graphics* g = trailS_.Begin(b)) {
    fx::DrawTrail(*g, s_, trail_, now);
    trailS_.Commit();
  }
}

void Engine::UpdateSpotlight() {
  if (!s_.spEnabled) {
    if (spotOn_) {
      for (auto& b : band_) { ShowWindow(b.hwnd(), SW_HIDE); b.shown = false; }
      hole_.Hide();
      holeSig_ = 0;
      spotOn_ = false;
    }
    return;
  }
  spotOn_ = true;
  const RectI area = EffectArea();
  const int cx = RoundI(smooth_.x), cy = RoundI(smooth_.y);
  const int h = static_cast<int>(std::ceil(s_.spRadius * (1.0 + s_.spFeather))) + 2;
  const RectI sq = Intersect(RectI{cx - h, cy - h, cx + h, cy + h}, area);
  const int alpha = static_cast<int>(std::lround(Clamp01(s_.spDim * s_.opacity) * 255.0));
  RectI strip[4];
  if (sq.empty()) {
    strip[0] = area;
  } else {
    strip[0] = RectI{area.l, area.t, area.r, sq.t};   // above
    strip[1] = RectI{area.l, sq.b, area.r, area.b};   // below
    strip[2] = RectI{area.l, sq.t, sq.l, sq.b};       // left
    strip[3] = RectI{sq.r, sq.t, area.r, sq.b};       // right
  }
  for (auto& b : band_) b.SetLook(s_.spColor, alpha);

  // Draw/move the soft-edged hole first, then reposition the four bands in one atomic batch.
  if (sq.empty()) {
    hole_.Hide();
    holeSig_ = 0;
  } else {
    const unsigned long long sig = (sv_ * 2654435761ull) ^ (static_cast<unsigned long long>(sq.w()) << 20) ^ (static_cast<unsigned long long>(sq.h()) << 36) ^
                                   (static_cast<unsigned long long>(cx - sq.l) << 4) ^ (static_cast<unsigned long long>(cy - sq.t) << 48);
    if (sig != holeSig_ || !hole_.visible()) {
      if (Graphics* g = hole_.Begin(sq)) {
        g->SetCompositingMode(CompositingModeSourceCopy);
        SolidBrush dimB(fx::Col(s_.spColor, s_.spDim * s_.opacity));
        g->FillRectangle(&dimB, Rect(sq.l, sq.t, sq.w(), sq.h()));
        for (const auto& ring : SpotlightRings(s_.spFeather, s_.spDim * s_.opacity)) {
          const double rad = s_.spRadius * ring.first;
          SolidBrush b(fx::Col(s_.spColor, ring.second));
          g->FillEllipse(&b, static_cast<REAL>(cx - rad), static_cast<REAL>(cy - rad), static_cast<REAL>(2 * rad), static_cast<REAL>(2 * rad));
        }
        g->SetCompositingMode(CompositingModeSourceOver);
        hole_.Commit();
        holeSig_ = sig;
      }
    } else {
      hole_.MoveTo(sq.l, sq.t);
    }
  }
  HDWP dwp = BeginDeferWindowPos(4);
  bool deferOk = dwp != nullptr;
  for (int i = 0; i < 4; ++i) {
    DimBand& b = band_[i];
    const RectI& r = strip[i];
    const bool show = !r.empty();
    if (!show && !b.shown) continue;
    const UINT flags = SWP_NOZORDER | SWP_NOACTIVATE | (show ? SWP_SHOWWINDOW : SWP_HIDEWINDOW);
    if (deferOk) {
      HDWP next = DeferWindowPos(dwp, b.hwnd(), nullptr, r.l, r.t, show ? r.w() : 0, show ? r.h() : 0, flags | (show ? 0 : (SWP_NOMOVE | SWP_NOSIZE)));
      if (next) dwp = next; else deferOk = false;
    }
    if (!deferOk) SetWindowPos(b.hwnd(), nullptr, r.l, r.t, show ? r.w() : 0, show ? r.h() : 0, flags | (show ? 0 : (SWP_NOMOVE | SWP_NOSIZE)));
    b.shown = show;
  }
  if (deferOk && dwp) EndDeferWindowPos(dwp);
}

bool Engine::EnsureCapture(int w, int h) {
  if (capDib_ && w <= capW_ && h <= capH_) return true;
  const int nw = (std::max)(w, capW_), nh = (std::max)(h, capH_);
  FreeCapture();
  BITMAPINFO bi = {};
  bi.bmiHeader.biSize = sizeof bi.bmiHeader;
  bi.bmiHeader.biWidth = nw;
  bi.bmiHeader.biHeight = -nh;
  bi.bmiHeader.biPlanes = 1;
  bi.bmiHeader.biBitCount = 32;
  bi.bmiHeader.biCompression = BI_RGB;
  HDC screen = GetDC(nullptr);
  capDC_ = CreateCompatibleDC(screen);
  void* bits = nullptr;
  capDib_ = CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
  ReleaseDC(nullptr, screen);
  if (!capDC_ || !capDib_ || !bits) { FreeCapture(); return false; }
  capOld_ = SelectObject(capDC_, capDib_);
  capBits_ = static_cast<unsigned char*>(bits);
  capW_ = nw;
  capH_ = nh;
  return true;
}

void Engine::FreeCapture() {
  if (capDC_) { if (capOld_) SelectObject(capDC_, capOld_); DeleteDC(capDC_); }
  if (capDib_) DeleteObject(capDib_);
  capDC_ = nullptr;
  capDib_ = nullptr;
  capOld_ = nullptr;
  capBits_ = nullptr;
  capW_ = capH_ = 0;
}

// Magnifier lens. The screen is read WITHOUT CAPTUREBLT, so layered windows (all of ours) are not part of the capture
// and the lens cannot feed back into itself.
void Engine::UpdateZoom() {
  if (!s_.zmEnabled) { zoomS_.Hide(); return; }
  const double R = s_.zmRadius;
  const int cx = RoundI(smooth_.x), cy = RoundI(smooth_.y);
  const RectI src = ZoomSourceRect(cx, cy, static_cast<int>(R), s_.zmFactor, virt_);
  const int w = src.w(), h = src.h();
  if (w < 2 || h < 2 || !EnsureCapture(w, h)) return;
  const RectI rc = CircleBounds(cx, cy, R + s_.zmBorderWidth + 14);
  Graphics* gp = zoomS_.Begin(rc);
  if (!gp) return;
  Graphics& g = *gp;
  HDC scr = GetDC(nullptr);
  BitBlt(capDC_, 0, 0, w, h, scr, src.l, src.t, SRCCOPY);
  ReleaseDC(nullptr, scr);
  const int cstride = capW_ * 4;
  for (int y = 0; y < h; ++y) {
    unsigned* row = reinterpret_cast<unsigned*>(capBits_ + static_cast<size_t>(y) * static_cast<size_t>(cstride));
    for (int x = 0; x < w; ++x) row[x] |= 0xFF000000u;  // GDI leaves alpha 0; make the copy opaque
  }
  Bitmap shot(w, h, cstride, PixelFormat32bppPARGB, capBits_);
  const REAL x = static_cast<REAL>(cx - R), y = static_cast<REAL>(cy - R), d = static_cast<REAL>(2 * R);
  Pen shadow(fx::Col(0x000000, 0.28 * s_.opacity), static_cast<REAL>(s_.zmBorderWidth + 8));
  g.DrawEllipse(&shadow, x, y, d, d);
  GraphicsState st = g.Save();
  GraphicsPath path;
  path.AddEllipse(x, y, d, d);
  g.SetClip(&path, CombineModeIntersect);
  g.SetInterpolationMode(s_.zmFactor >= 4.0 ? InterpolationModeNearestNeighbor : InterpolationModeHighQualityBilinear);
  g.DrawImage(&shot, RectF(x, y, d, d), 0.0f, 0.0f, static_cast<REAL>(w), static_cast<REAL>(h), UnitPixel);
  g.Restore(st);
  if (s_.zmBorder) {
    Pen border(fx::Col(s_.zmBorderColor, s_.opacity), static_cast<REAL>(s_.zmBorderWidth));
    g.DrawEllipse(&border, x, y, d, d);
  }
  zoomS_.Commit();
}

std::wstring Engine::DrawHintText() const {
  wchar_t buf[256];
  swprintf(buf, 256, L"DRAW  \u00B7  %ls  \u00B7  %.0f px      Esc exit   Ctrl+Z undo   Del clear   1-5 tools   C colour   [ ] size   right-click undo",
           kToolNames[Clamp(s_.dwTool, 0, 4)], s_.dwTool == 1 ? s_.dwHlWidth : s_.dwWidth);
  return buf;
}

void Engine::UpdateHud(double now) {
  const RectI mon = CursorMonitor();
  const unsigned long long monSig = (static_cast<unsigned long long>(static_cast<unsigned>(mon.l)) << 32) ^ static_cast<unsigned>(mon.t);
  // keystrokes: labels fade, so redraw every frame while any is on screen
  if (s_.kvEnabled && !keys_.empty()) {
    const RectI b = Intersect(fx::KeyBarBounds(s_, mon), mon);
    if (!b.empty()) {
      if (Graphics* g = keysS_.Begin(b)) { fx::DrawKeyLabels(*g, s_, keys_, now, mon); keysS_.Commit(); }
    }
  } else keysS_.Hide();
  // click counter: static between clicks
  if (s_.ctEnabled) {
    const unsigned long long sig = (sv_ * 40503ull) ^ (counterVer_ << 24) ^ monSig;
    if (sig != counterSig_ || !counterS_.visible()) {
      const RectI b = Intersect(fx::CounterBounds(s_, mon), mon);
      if (!b.empty()) {
        if (Graphics* g = counterS_.Begin(b)) { fx::DrawCounter(*g, s_, counter_, mon); counterS_.Commit(); counterSig_ = sig; }
      }
    }
  } else { counterS_.Hide(); counterSig_ = 0; }
  // drawing-mode banner
  if (draw_ && s_.dwHint) {
    const unsigned long long sig = (sv_ * 69069ull) ^ monSig ^ (static_cast<unsigned long long>(s_.dwTool) << 8);
    if (sig != hintSig_ || !hintS_.visible()) {
      const RectI b = Intersect(fx::HintBounds(mon), mon);
      if (!b.empty()) {
        if (Graphics* g = hintS_.Begin(b)) { fx::DrawHint(*g, s_, DrawHintText(), s_.dwColor, mon); hintS_.Commit(); hintSig_ = sig; }
      }
    }
  } else { hintS_.Hide(); hintSig_ = 0; }
}

void Engine::UpdateAnnotations(double now) {
  const bool show = draw_ || !ann_.empty();
  for (auto& o : ov_) {
    if (!show) { o->Show(false); continue; }
    const bool wasVisible = o->visible();
    o->Show(true);
    o->SetInteractive(draw_);
    if (!wasVisible) o->ForceFull();
    o->Render(s_, ann_, now);
  }
}

void Engine::OnDrawMouse(UINT m, int x, int y) {
  if (!draw_) return;
  const double now = plat::NowSec();
  const PointF p{static_cast<double>(x), static_cast<double>(y)};
  const double width = s_.dwTool == 1 ? s_.dwHlWidth : s_.dwWidth;
  switch (m) {
    case WM_LBUTTONDOWN: ann_.Begin(static_cast<Tool>(s_.dwTool), s_.dwColor, width, p, now); break;
    case WM_MOUSEMOVE: if (ann_.drawing()) ann_.Add(p); break;
    case WM_LBUTTONUP: if (ann_.drawing()) { ann_.Add(p); ann_.End(now); } break;
    case WM_RBUTTONDOWN: if (ann_.drawing()) ann_.End(now); ann_.Undo(); break;
    default: return;
  }
  dirty_ = true;
}

}  // namespace pcs
