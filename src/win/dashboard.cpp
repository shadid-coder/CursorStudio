#include "dashboard.hpp"

#include <windowsx.h>

#include <cmath>

#include "../core/hotkey.hpp"
#include "../core/privacy.hpp"
#include "app.hpp"
#include "effects.hpp"

using namespace Gdiplus;

namespace pcs {

static const float kSidebarW = 224.0f, kHeaderH = 72.0f;
static const wchar_t* kNavNames[8] = {L"Overview", L"Effects", L"Drawing", L"Keystrokes", L"Presets", L"Shortcuts", L"Privacy", L"Settings"};
static const ui::Icon kNavIcons[8] = {ui::Icon::Home, ui::Icon::Effects, ui::Icon::Draw, ui::Icon::Keys,
                                      ui::Icon::Presets, ui::Icon::Shortcuts, ui::Icon::Shield, ui::Icon::Settings};
static const UINT_PTR kTimerFrame = 1, kTimerFg = 2;
enum Action { ACT_PANIC = 1, ACT_PRESENT, ACT_RESET, ACT_EXIT };

Dashboard::Dashboard(App& app) : app_(app) {
  dark_ = ui::DarkTheme();
  light_ = ui::LightTheme();
  theme_ = &dark_;
}
Dashboard::~Dashboard() {
  if (hwnd_) { SetWindowLongPtrW(hwnd_, GWLP_USERDATA, 0); DestroyWindow(hwnd_); hwnd_ = nullptr; }
}

bool Dashboard::Create(HINSTANCE inst) {
  WNDCLASSEXW wc = {};
  wc.cbSize = sizeof wc;
  wc.lpfnWndProc = &Dashboard::Proc;
  wc.hInstance = inst;
  wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  wc.hIcon = app_.icon();
  wc.hIconSm = app_.iconSmall();
  wc.lpszClassName = L"PCS_Dashboard";
  if (!RegisterClassExW(&wc)) return false;
  hwnd_ = CreateWindowExW(0, L"PCS_Dashboard", L"Private Cursor Studio", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                          CW_USEDEFAULT, CW_USEDEFAULT, 1220, 800, nullptr, nullptr, inst, this);
  if (!hwnd_) return false;
  scale_ = static_cast<float>(GetDpiForWindow(hwnd_)) / 96.0f;
  if (scale_ < 1.0f) scale_ = 1.0f;
  SetWindowPos(hwnd_, nullptr, 0, 0, static_cast<int>(1220 * scale_), static_cast<int>(800 * scale_), SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
  // centre on the monitor under the cursor
  RECT r;
  GetWindowRect(hwnd_, &r);
  HMONITOR mon = MonitorFromWindow(hwnd_, MONITOR_DEFAULTTOPRIMARY);
  MONITORINFO mi = {};
  mi.cbSize = sizeof mi;
  if (GetMonitorInfoW(mon, &mi)) {
    int w = r.right - r.left, h = r.bottom - r.top;
    SetWindowPos(hwnd_, nullptr, mi.rcWork.left + (mi.rcWork.right - mi.rcWork.left - w) / 2,
                 mi.rcWork.top + (mi.rcWork.bottom - mi.rcWork.top - h) / 2, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
  }
  ApplyWindowSettings();
  return true;
}

void Dashboard::ApplyWindowSettings() {
  if (!hwnd_) return;
  // Keeps the configuration UI out of OBS / screen recordings unless the user opts out (Windows 10 2004+).
  SetWindowDisplayAffinity(hwnd_, app_.settings().hideDashboardFromCapture ? WDA_EXCLUDEFROMCAPTURE : WDA_NONE);
  Invalidate();
}
void Dashboard::Show() {
  if (!hwnd_) return;
  if (IsIconic(hwnd_)) ShowWindow(hwnd_, SW_RESTORE); else ShowWindow(hwnd_, SW_SHOW);
  SetForegroundWindow(hwnd_);
  Invalidate();
}
void Dashboard::Hide() {
  if (hwnd_) ShowWindow(hwnd_, SW_HIDE);
}
bool Dashboard::visible() const { return hwnd_ && IsWindowVisible(hwnd_) && !IsIconic(hwnd_); }
void Dashboard::Invalidate() { if (hwnd_ && IsWindowVisible(hwnd_)) InvalidateRect(hwnd_, nullptr, FALSE); }
void Dashboard::Repaint() { if (hwnd_) { InvalidateRect(hwnd_, nullptr, FALSE); UpdateWindow(hwnd_); } }

LRESULT CALLBACK Dashboard::Proc(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (m == WM_NCCREATE) SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams));
  auto* self = reinterpret_cast<Dashboard*>(GetWindowLongPtrW(h, GWLP_USERDATA));
  return self ? self->Handle(h, m, w, l) : DefWindowProcW(h, m, w, l);
}

LRESULT Dashboard::Handle(HWND h, UINT m, WPARAM w, LPARAM l) {
  switch (m) {
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: OnPaint(); return 0;
    case WM_SIZE: Invalidate(); return 0;
    case WM_CLOSE: {
      // The window's close button must never leave the user unable to quit: by default it asks.
      int act = app_.settings().closeAction;
      if (act == 0) {
        int r = MessageBoxW(h, L"Exit Private Cursor Studio completely?\n\nYes = exit now\nNo = keep running in the system tray\nCancel = stay here",
                            L"Private Cursor Studio", MB_YESNOCANCEL | MB_ICONQUESTION);
        act = r == IDYES ? 2 : (r == IDNO ? 1 : -1);
      }
      if (act == 2) app_.Quit();
      else if (act == 1) Hide();
      return 0;
    }
    case WM_DPICHANGED: {
      scale_ = static_cast<float>(HIWORD(w)) / 96.0f;
      const RECT* r = reinterpret_cast<const RECT*>(l);
      SetWindowPos(h, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
      return 0;
    }
    case WM_GETMINMAXINFO: {
      auto* mm = reinterpret_cast<MINMAXINFO*>(l);
      mm->ptMinTrackSize.x = static_cast<LONG>(940 * scale_);
      mm->ptMinTrackSize.y = static_cast<LONG>(640 * scale_);
      return 0;
    }
    case WM_MOUSEMOVE:
      if (!tracking_) { TRACKMOUSEEVENT t = {sizeof t, TME_LEAVE, h, 0}; TrackMouseEvent(&t); tracking_ = true; }
      ui_.in.mx = GET_X_LPARAM(l) / scale_;
      ui_.in.my = GET_Y_LPARAM(l) / scale_;
      Repaint();
      return 0;
    case WM_MOUSELEAVE: tracking_ = false; ui_.in.mx = ui_.in.my = -1; Repaint(); return 0;
    case WM_LBUTTONDOWN:
      SetCapture(h);
      ui_.in.mx = GET_X_LPARAM(l) / scale_;
      ui_.in.my = GET_Y_LPARAM(l) / scale_;
      ui_.in.down = ui_.in.pressed = true;
      Repaint();
      return 0;
    case WM_LBUTTONUP:
      if (GetCapture() == h) ReleaseCapture();
      ui_.in.mx = GET_X_LPARAM(l) / scale_;
      ui_.in.my = GET_Y_LPARAM(l) / scale_;
      ui_.in.down = false;
      ui_.in.released = true;
      Repaint();
      return 0;
    case WM_MOUSEWHEEL: {
      float d = static_cast<float>(GET_WHEEL_DELTA_WPARAM(w)) / WHEEL_DELTA;
      scroll_[page_] -= d * 64.0f;
      Repaint();
      return 0;
    }
    case WM_CHAR:
      if (w >= 32 && w != 127) ui_.in.typed += static_cast<wchar_t>(w);
      Repaint();
      return 0;
    case WM_KEYDOWN: case WM_SYSKEYDOWN:
      if (captureIndex_ >= 0) { OnShortcutKey(static_cast<UINT>(w)); Repaint(); return 0; }
      ui_.in.key = static_cast<int>(w);
      Repaint();
      return 0;
    case WM_TIMER:
      if (w == kTimerFrame) Invalidate();
      else if (w == kTimerFg) {
        if (--fgCountdown_ <= 0) { KillTimer(h, kTimerFg); CaptureForegroundApp(); }
        else Invalidate();
      }
      return 0;
    case WM_PCS_COLORPICK: PickColor(); return 0;
    case WM_PCS_ACTION:
      if (w == ACT_PANIC) app_.TogglePanic();
      else if (w == ACT_PRESENT) app_.TogglePresentation();
      else if (w == ACT_EXIT) app_.Quit();
      else if (w == ACT_RESET) {
        if (MessageBoxW(hwnd_, L"Reset every setting and shortcut to defaults?\nYour saved presets are kept.", L"Private Cursor Studio",
                        MB_YESNO | MB_ICONQUESTION) == IDYES)
          app_.ResetAllSettings();
      }
      return 0;
  }
  return DefWindowProcW(h, m, w, l);
}

// ---------------------------------------------------------------- interactions
bool Dashboard::OnShortcutKey(UINT vkc) {
  if (vkc == VK_ESCAPE) { captureIndex_ = -1; return true; }
  if (vkc == VK_SHIFT || vkc == VK_CONTROL || vkc == VK_MENU || vkc == VK_LWIN || vkc == VK_RWIN) return false;
  Hotkey hk;
  if (GetKeyState(VK_CONTROL) & 0x8000) hk.mods |= kModCtrl;
  if (GetKeyState(VK_MENU) & 0x8000) hk.mods |= kModAlt;
  if (GetKeyState(VK_SHIFT) & 0x8000) hk.mods |= kModShift;
  if (GetKeyState(VK_LWIN) & 0x8000 || GetKeyState(VK_RWIN) & 0x8000) hk.mods |= kModWin;
  hk.vk = vkc;
  size_t idx = static_cast<size_t>(captureIndex_);
  captureIndex_ = -1;
  if (HotkeyKeyName(vkc).empty()) { app_.Toast(L"That key can't be used in a shortcut."); return true; }
  std::string err;
  bool ok = app_.SetHotkey(idx, FormatHotkey(hk), &err);
  if (!ok && !err.empty()) app_.Toast(plat::Widen(err), 6.0);
  else if (ok) app_.Toast(L"Shortcut updated", 2.0);
  return true;
}

void Dashboard::CaptureForegroundApp() {
  HWND fg = GetForegroundWindow();
  DWORD pid = 0;
  if (fg) GetWindowThreadProcessId(fg, &pid);
  std::string exe = pid ? plat::ProcessExeLower(pid) : "";
  if (exe.empty()) { app_.Toast(L"Could not identify that app (it may be running as administrator)."); return; }
  if (pid == GetCurrentProcessId()) { app_.Toast(L"Switch to the app you want to exclude within 3 seconds, then wait."); return; }
  app_.ExcludeApp(exe);
  app_.Toast(L"Excluded: " + plat::Widen(exe), 4.0);
}

void Dashboard::PickColor() {
  if (!pickTarget_) return;
  static COLORREF custom[16] = {};
  uint32_t* target = pickTarget_;
  pickTarget_ = nullptr;
  Rgb c = Unpack(*target);
  CHOOSECOLORW cc = {};
  cc.lStructSize = sizeof cc;
  cc.hwndOwner = hwnd_;
  cc.rgbResult = RGB(c.r, c.g, c.b);
  cc.lpCustColors = custom;
  cc.Flags = CC_FULLOPEN | CC_RGBINIT;
  if (ChooseColorW(&cc)) {
    *target = (static_cast<uint32_t>(GetRValue(cc.rgbResult)) << 16) | (static_cast<uint32_t>(GetGValue(cc.rgbResult)) << 8) |
              GetBValue(cc.rgbResult);
    app_.OnSettingsEdited();
  }
  Invalidate();
}

// ---------------------------------------------------------------- painting
void Dashboard::OnPaint() {
  PAINTSTRUCT ps;
  HDC hdc = BeginPaint(hwnd_, &ps);
  RECT rc;
  GetClientRect(hwnd_, &rc);
  int w = rc.right - rc.left, h = rc.bottom - rc.top;
  if (w > 0 && h > 0) {
    if (!back_ || backW_ != w || backH_ != h) {
      back_.reset(new Bitmap(w, h, PixelFormat32bppPARGB));
      backW_ = w;
      backH_ = h;
    }
    {
      Graphics g(back_.get());
      g.SetSmoothingMode(SmoothingModeAntiAlias);
      g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
      g.SetPixelOffsetMode(PixelOffsetModeHalf);
      g.ScaleTransform(scale_, scale_);
      double now = plat::NowSec();
      float dt = static_cast<float>((std::min)(0.05, now - lastPaint_));
      lastPaint_ = now;
      theme_ = app_.settings().uiTheme == 1 ? &light_ : &dark_;
      g_ = &g;
      ui_.Begin(&g, theme_, now, dt);
      DrawFrame(g, w / scale_, h / scale_);
      g_ = nullptr;
    }
    Graphics screen(hdc);
    screen.DrawImage(back_.get(), 0, 0, w, h);  // explicit size: ignore bitmap DPI metadata
  }
  EndPaint(hwnd_, &ps);

  // consequences of this frame's interaction (outside of the paint scope)
  if (ui_.pendingColor) { pickTarget_ = ui_.pendingColor; PostMessageW(hwnd_, WM_PCS_COLORPICK, 0, 0); }
  bool changed = ui_.changed;
  bool need = ui_.animating || page_ == 1 || fgCountdown_ > 0 || !app_.ToastText().empty() || captureIndex_ >= 0;
  ui_.EndFrame();
  if (need && !timerOn_) { SetTimer(hwnd_, kTimerFrame, 16, nullptr); timerOn_ = true; }
  else if (!need && timerOn_) { KillTimer(hwnd_, kTimerFrame); timerOn_ = false; }
  if (changed) app_.OnSettingsEdited();
}

void Dashboard::DrawFrame(Graphics& g, float W, float H) {
  const auto& th = *theme_;
  g.Clear(th.bg);
  // ---- sidebar + header (interactive over the whole window) ----
  ui_.SetViewport(RectF(0, 0, W, H));
  DrawSidebar(H);
  DrawHeader(W);

  // ---- scrolling content ----
  float vpX = kSidebarW, vpY = kHeaderH, vpW = W - kSidebarW, vpH = H - kHeaderH;
  contentVp_ = RectF(vpX, vpY, vpW, vpH);
  ui_.SetViewport(contentVp_);
  g.SetClip(contentVp_);
  float colW = (std::min)(860.0f, vpW - 72.0f);
  float colX = vpX + (std::max)(36.0f, (vpW - colW) / 2);
  float maxScroll = (std::max)(0.0f, contentH_ - vpH + 28.0f);
  scroll_[page_] = Clamp(scroll_[page_], 0.0f, maxScroll);
  float top = vpY + 8 - scroll_[page_];
  ui_.SetColumn(colX, colW, top);
  ui_.SetSalt(static_cast<uint32_t>(page_ + 1) * 7919u);
  switch (page_) {
    case 0: PageHome(); break;
    case 1: PageEffects(); break;
    case 2: PageDrawing(); break;
    case 3: PageKeys(); break;
    case 4: PagePresets(); break;
    case 5: PageShortcuts(); break;
    case 6: PagePrivacy(); break;
    default: PageSettings(); break;
  }
  contentH_ = ui_.y() - top;
  g.ResetClip();

  // scrollbar
  if (maxScroll > 0) {
    float trackH = vpH - 16, thumbH = (std::max)(36.0f, trackH * vpH / (contentH_ + 28.0f));
    float ty = vpY + 8 + (trackH - thumbH) * (scroll_[page_] / maxScroll);
    SolidBrush b(Color(70, 160, 165, 180));
    GraphicsPath p;
    fx::RoundRectPath(p, W - 10, ty, 5, thumbH, 2.5f);
    g.FillPath(&b, &p);
  }
}

void Dashboard::DrawSidebar(float H) {
  const auto& th = *theme_;
  SolidBrush sb(th.sidebar);
  g_->FillRectangle(&sb, 0.0f, 0.0f, kSidebarW, H);
  Pen sep(th.border, 1.0f);
  g_->DrawLine(&sep, kSidebarW, 0.0f, kSidebarW, H);

  // logo
  Pen ring(th.accent, 3.0f);
  g_->DrawEllipse(&ring, 24.0f, 24.0f, 28.0f, 28.0f);
  SolidBrush dot(th.text);
  g_->FillEllipse(&dot, 35.5f, 35.5f, 5.0f, 5.0f);
  ui_.Text(L"Private Cursor", RectF(64, 18, 150, 22), 15.5f, true, th.text);
  ui_.Text(L"Studio", RectF(64, 38, 150, 20), 13.5f, false, th.dim);

  for (int i = 0; i < 8; ++i) {
    RectF r(18, 84.0f + i * 46.0f, kSidebarW - 36, 40);
    if (ui_.NavItem(r, kNavIcons[i], kNavNames[i], page_ == i)) { page_ = i; }
  }

  // status block
  const Settings& s = app_.settings();
  const wchar_t* st = app_.panic() ? L"Hidden (emergency)" : !s.masterEnabled ? L"Effects off" : app_.presentation() ? L"Presentation mode" : app_.drawing() ? L"Drawing" : L"Active";
  Color sc = app_.panic() ? th.danger : !s.masterEnabled ? th.warn : th.ok;
  RectF box(18, H - 112, kSidebarW - 36, 92);
  ui_.FillRound(box, 12, th.card);
  ui_.StrokeRound(box, 12, th.border);
  SolidBrush sd(sc);
  g_->FillEllipse(&sd, box.X + 14, box.Y + 15, 9.0f, 9.0f);
  ui_.Text(st, RectF(box.X + 30, box.Y + 8, box.Width - 36, 24), 13.5f, true, th.text);
  ui_.Text(app_.paths().portable ? L"Portable mode" : L"Installed mode", RectF(box.X + 14, box.Y + 34, box.Width - 20, 20), 12, false, th.dim);
  ui_.Text(L"100% offline \u2022 no telemetry", RectF(box.X + 14, box.Y + 56, box.Width - 20, 20), 12, false, th.dim);
}

void Dashboard::DrawHeader(float W) {
  const auto& th = *theme_;
  Settings& s = app_.settings();
  std::wstring toast = app_.ToastText();
  if (!toast.empty()) {
    float tw = (std::min)(ui_.TextWidth(toast, 13.5f, true) + 36.0f, W - kSidebarW - 560.0f);
    RectF r(kSidebarW + 28, 18, (std::max)(120.0f, tw), 36);
    ui_.FillRound(r, 18, th.cardHi);
    ui_.Text(toast, RectF(r.X + 18, r.Y, r.Width - 30, r.Height), 13.5f, true, th.text);
  }
  float x = W - 28;
  x -= 84; if (ui_.Button(RectF(x, 18, 84, 36), L"Exit", ui::BtnStyle::Ghost)) PostMessageW(hwnd_, WM_PCS_ACTION, ACT_EXIT, 0);
  x -= 12 + 164; if (ui_.Button(RectF(x, 18, 164, 36), L"Emergency hide", app_.panic() ? ui::BtnStyle::Primary : ui::BtnStyle::Danger)) PostMessageW(hwnd_, WM_PCS_ACTION, ACT_PANIC, 0);
  x -= 176; if (ui_.Button(RectF(x, 18, 164, 36), app_.presentation() ? L"Stop presentation" : L"Presentation mode", app_.presentation() ? ui::BtnStyle::Primary : ui::BtnStyle::Ghost)) PostMessageW(hwnd_, WM_PCS_ACTION, ACT_PRESENT, 0);
  x -= 124; if (ui_.Button(RectF(x, 18, 112, 36), s.masterEnabled ? L"Effects: ON" : L"Effects: OFF", s.masterEnabled ? ui::BtnStyle::Primary : ui::BtnStyle::Ghost)) {
    s.masterEnabled = !s.masterEnabled;
    ui_.changed = true;
  }
}

// ---------------------------------------------------------------- helpers
bool Dashboard::Pct(const wchar_t* label, double& v, double lo, double hi) {
  double p = v * 100.0;
  if (ui_.SliderD(label, p, lo * 100.0, hi * 100.0, L"%", 0)) { v = p / 100.0; return true; }
  return false;
}

bool Dashboard::PositionRows(const wchar_t* vLabel, const wchar_t* hLabel, int& pos) {
  int v = pos / 3, col = pos % 3;
  int hIdx = col == 1 ? 0 : (col == 0 ? 1 : 2);  // Left, Center, Right
  bool a = ui_.Segmented(vLabel, v, {L"Bottom", L"Top"});
  bool b = ui_.Segmented(hLabel, hIdx, {L"Left", L"Center", L"Right"});
  if (a || b) { pos = v * 3 + (hIdx == 0 ? 1 : (hIdx == 1 ? 0 : 2)); return true; }
  return false;
}

int Dashboard::ChipLines(const std::vector<std::wstring>& labels) {
  float x = 0, maxW = ui_.InnerW() > 0 ? ui_.InnerW() : 700.0f;
  int lines = 1;
  for (auto& l : labels) {
    float w = ui_.TextWidth(l, 13, true) + 34.0f;
    if (x + w > maxW && x > 0) { ++lines; x = 0; }
    x += w + 10.0f;
  }
  return lines;
}

int Dashboard::ChipFlow(const std::vector<std::wstring>& labels, int selected) {
  float x0 = ui_.InnerX(), x = x0, maxX = x0 + ui_.InnerW(), y = ui_.y() + 4;
  int clicked = -1, lines = 1;
  for (size_t i = 0; i < labels.size(); ++i) {
    float w = ui_.TextWidth(labels[i], 13, true) + 34.0f;
    if (x + w > maxX && x > x0) { x = x0; y += 42.0f; ++lines; }
    if (ui_.Chip(RectF(x, y, w, 32), labels[i].c_str(), static_cast<int>(i) == selected)) clicked = static_cast<int>(i);
    x += w + 10.0f;
  }
  ui_.Space(lines * 42.0f + 4.0f);
  return clicked;
}

// ---------------------------------------------------------------- pages
void Dashboard::PageHome() {
  Settings& s = app_.settings();
  ui_.PageTitle(L"Overview", L"Your cursor, made visible. Everything runs locally on this PC.");
  ui_.CardBegin(L"Quick toggles", 7);
  ui_.Toggle(L"Cursor highlight", s.hlEnabled, L"Animated ring, disc, crosshair, dashed or laser pointer");
  ui_.Toggle(L"Click ripple", s.rpEnabled, L"Left, right and middle clicks each get their own colour");
  ui_.Toggle(L"Cursor trail", s.trEnabled, L"A fading, optionally rainbow tail behind the pointer");
  ui_.Toggle(L"Spotlight", s.spEnabled, L"Dim the screen except around the cursor");
  ui_.Toggle(L"Zoom lens", s.zmEnabled, L"A magnifier that follows the cursor");
  ui_.Toggle(L"Click counter", s.ctEnabled, L"Counts left, right, middle and double clicks");
  ui_.Toggle(L"Keystroke display", s.kvEnabled, L"Off by default. Shortcuts only, never passwords");
  ui_.CardEnd();

  std::vector<std::wstring> names;
  for (auto& n : app_.AllPresetNames()) names.push_back(plat::Widen(n));
  int sel = -1;
  for (size_t i = 0; i < names.size(); ++i) if (plat::Narrow(names[i]) == s.activePreset) sel = static_cast<int>(i);
  float rows = (ChipLines(names) * 42.0f + 8.0f) / 48.0f;
  ui_.CardBegin(L"Presets", rows);
  int c = ChipFlow(names, sel);
  ui_.CardEnd();
  if (c >= 0) app_.ApplyPreset(plat::Narrow(names[static_cast<size_t>(c)]));

  ui_.CardBegin(L"Actions", 3);
  if (ui_.RowButton(L"Drawing mode", app_.drawing() ? L"Stop drawing" : L"Start drawing", ui::BtnStyle::Primary, 170, L"Annotate the screen. Esc to exit")) app_.ToggleDraw();
  if (ui_.RowButton(L"Reset click counter", L"Reset", ui::BtnStyle::Ghost, 170)) app_.ResetCounter();
  if (ui_.RowButton(L"Shortcuts", L"Edit shortcuts", ui::BtnStyle::Ghost, 170, L"All global shortcuts are customisable")) page_ = 5;
  ui_.CardEnd();

  const ClickCounter& cc = app_.counter();
  ui_.CardBegin(L"Live status", 4);
  ui_.InfoRow(L"Clicks (left / right / middle)", std::to_wstring(cc.left()) + L" / " + std::to_wstring(cc.right()) + L" / " + std::to_wstring(cc.middle()) + L"   (double: " + std::to_wstring(cc.doubles()) + L")");
  ui_.InfoRow(L"Monitors with overlay", std::to_wstring(app_.monitorCount()));
  ui_.InfoRow(L"Mouse hook (click events only)", app_.mouseHookActive() ? L"active" : L"off");
  ui_.InfoRow(L"Keyboard hook", app_.keyboardHookActive() ? L"active (keystroke display on)" : L"off (nothing is read from the keyboard)");
  ui_.CardEnd();
}

void Dashboard::DrawPreview(Graphics& g, const RectF& area) {
  const Settings& s = app_.settings();
  const double now = plat::NowSec();
  GraphicsPath clip;
  fx::RoundRectPath(clip, area.X, area.Y, area.Width, area.Height, 14);
  GraphicsState st = g.Save();
  g.SetClip(&clip, CombineModeIntersect);
  LinearGradientBrush bg(area, Color(255, 18, 22, 36), Color(255, 40, 30, 58), 35.0f);
  g.FillRectangle(&bg, area);
  Pen grid(Color(16, 255, 255, 255), 1.0f);
  for (float x = area.X; x < area.X + area.Width; x += 32) g.DrawLine(&grid, x, area.Y, x, area.Y + area.Height);
  for (float y = area.Y; y < area.Y + area.Height; y += 32) g.DrawLine(&grid, area.X, y, area.X + area.Width, y);

  double cx = area.X + area.Width / 2 + std::sin(now * 0.9) * area.Width * 0.3;
  double cy = area.Y + area.Height / 2 + std::sin(now * 1.7) * area.Height * 0.22;
  pTrail_.Add(cx, cy, now);
  pTrail_.Prune(now, fx::TrailLifeSec(s));
  pRip_.Prune(now, fx::RippleDurationSec(s));
  if (now > pNext_) { pRip_.Add(cx, cy, static_cast<Button>(pClick_++ % 3), now); pNext_ = now + 1.6; }

  if (s.spEnabled) {
    GraphicsPath p;
    double rad = (std::min)(s.spRadius * 0.45, area.Height * 0.48);
    p.AddRectangle(area);
    p.AddEllipse(static_cast<REAL>(cx - rad), static_cast<REAL>(cy - rad), static_cast<REAL>(2 * rad), static_cast<REAL>(2 * rad));
    p.SetFillMode(FillModeAlternate);
    SolidBrush dim(fx::Col(s.spColor, s.spDim * s.opacity));
    g.FillPath(&dim, &p);
  }
  if (s.trEnabled) fx::DrawTrail(g, s, pTrail_, now);
  if (s.rpEnabled) for (const auto& r : pRip_.items()) fx::DrawRipple(g, s, r, now);
  if (s.hlEnabled) fx::DrawHighlight(g, s, cx, cy, now, false, false, false);
  g.Restore(st);
  ui_.StrokeRound(area, 14, theme_->border);
  ui_.Text(L"Live preview", RectF(area.X + 16, area.Y + 8, 200, 20), 12, true, Color(150, 255, 255, 255));
  if (s.zmEnabled) ui_.Text(L"Zoom lens shows live on the real screen", RectF(area.X + area.Width - 316, area.Y + 8, 300, 20), 12, false, Color(130, 255, 255, 255), StringAlignmentFar);
}

void Dashboard::PageEffects() {
  Settings& s = app_.settings();
  ui_.PageTitle(L"Effects", L"Every effect is independent. Changes apply instantly.");
  // preview card (custom, fixed height)
  float cardY = ui_.y();
  ui_.CardBegin(L"", 2.4f);
  DrawPreview(*g_, RectF(ui_.InnerX() - 6, cardY + 12, ui_.InnerW() + 12, 150));
  ui_.CardEnd();

  ui_.CardBegin(L"Cursor highlight", 11);
  ui_.Toggle(L"Enabled##hl", s.hlEnabled);
  ui_.Segmented(L"Style", s.hlStyle, {L"Ring", L"Disc", L"Cross", L"Dashed", L"Laser"});
  ui_.Swatches(L"Colour##hl", s.hlColor);
  ui_.SliderD(L"Size##hl", s.hlRadius, 12, 160, L" px", 0);
  ui_.SliderD(L"Thickness##hl", s.hlThickness, 1, 20, L" px", 0);
  Pct(L"Opacity##hl", s.hlOpacity, 0.05, 1.0);
  ui_.Toggle(L"Breathing / rotation", s.hlPulse);
  ui_.SliderD(L"Animation speed##hl", s.hlPulseSpeed, 0.2, 4.0, L"\u00D7", 1);
  ui_.Toggle(L"Lag compensation", s.hlPredict, L"Predicts the cursor a few milliseconds ahead so the ring sticks to the pointer");
  Pct(L"Follow smoothing", s.hlSmoothing, 0.0, 0.9);
  ui_.SliderI(L"Hide when idle (0 = never)", s.hlIdleHideSec, 0, 30, L" s");
  ui_.CardEnd();

  ui_.CardBegin(L"Click ripple", 9);
  ui_.Toggle(L"Enabled##rp", s.rpEnabled);
  ui_.Toggle(L"Ring changes colour while a button is held", s.rpHoldRing);
  ui_.Swatches(L"Left click", s.rpLeftColor);
  ui_.Swatches(L"Right click", s.rpRightColor);
  ui_.Swatches(L"Middle click", s.rpMidColor);
  ui_.SliderD(L"Max size", s.rpMaxRadius, 20, 200, L" px", 0);
  ui_.SliderI(L"Duration", s.rpDurationMs, 150, 2000, L" ms");
  ui_.SliderD(L"Thickness##rp", s.rpThickness, 1, 16, L" px", 0);
  Pct(L"Opacity##rp", s.rpOpacity, 0.05, 1.0);
  ui_.CardEnd();

  ui_.CardBegin(L"Cursor trail", 6);
  ui_.Toggle(L"Enabled##tr", s.trEnabled);
  ui_.Segmented(L"Style##tr", s.trStyle, {L"Solid", L"Rainbow"});
  ui_.Swatches(L"Colour##tr", s.trColor);
  ui_.SliderI(L"Length", s.trLifetimeMs, 100, 2000, L" ms");
  ui_.SliderD(L"Width", s.trWidth, 2, 40, L" px", 0);
  Pct(L"Opacity##tr", s.trOpacity, 0.05, 1.0);
  ui_.CardEnd();

  ui_.CardBegin(L"Spotlight", 5);
  ui_.Toggle(L"Enabled##sp", s.spEnabled, L"Cheap to render: only the area around the cursor is redrawn");
  ui_.SliderD(L"Radius", s.spRadius, 60, 600, L" px", 0);
  Pct(L"Dimming", s.spDim, 0.1, 0.95);
  Pct(L"Soft edge", s.spFeather, 0.0, 1.0);
  ui_.Swatches(L"Dim colour", s.spColor);
  ui_.CardEnd();

  ui_.CardBegin(L"Zoom lens", 5);
  ui_.Toggle(L"Enabled##zm", s.zmEnabled);
  ui_.SliderD(L"Magnification", s.zmFactor, 1.25, 8.0, L"\u00D7", 2);
  ui_.SliderD(L"Lens radius", s.zmRadius, 60, 400, L" px", 0);
  ui_.Toggle(L"Border", s.zmBorder);
  ui_.Swatches(L"Border colour", s.zmBorderColor);
  ui_.CardEnd();

  ui_.CardBegin(L"Global", 3);
  Pct(L"Overall opacity", s.opacity, 0.1, 1.0);
  ui_.SliderD(L"Overall animation speed", s.speed, 0.25, 3.0, L"\u00D7", 2);
  ui_.Segmented(L"Show effects on", s.monitorMode, {L"All monitors", L"Cursor's monitor"});
  ui_.CardEnd();
}

void Dashboard::PageDrawing() {
  Settings& s = app_.settings();
  ui_.PageTitle(L"Drawing & annotations", L"Draw on top of anything. Nothing is saved to disk.");
  ui_.CardBegin(L"Tools", 6);
  ui_.Segmented(L"Tool", s.dwTool, {L"Pen", L"Marker", L"Arrow", L"Rect", L"Ellipse"});
  ui_.Swatches(L"Colour##dw", s.dwColor);
  ui_.SliderD(L"Pen width", s.dwWidth, 1, 40, L" px", 0);
  ui_.SliderD(L"Marker width", s.dwHlWidth, 8, 80, L" px", 0);
  ui_.SliderI(L"Auto-fade after (0 = keep)", s.dwFadeSeconds, 0, 60, L" s");
  ui_.Toggle(L"Show help banner while drawing", s.dwHint);
  ui_.CardEnd();

  ui_.CardBegin(L"Session", 3);
  if (ui_.RowButton(L"Drawing mode", app_.drawing() ? L"Stop drawing" : L"Start drawing", ui::BtnStyle::Primary, 170, L"Mouse input goes to the overlay while drawing")) app_.ToggleDraw();
  ui_.Note(L"While drawing:  Esc exit \u2022 Ctrl+Z undo \u2022 Del clear \u2022 1-5 pick tool \u2022 C cycle colour \u2022 [ ] size \u2022 right-click undo");
  ui_.Note(L"Tip: for OBS, add a Display Capture source. Window Capture cannot see overlays.");
  ui_.CardEnd();
}

void Dashboard::PageKeys() {
  Settings& s = app_.settings();
  ui_.PageTitle(L"Keystroke display", L"Optional, off by default, and built to never show what you type privately.");
  ui_.CardBegin(L"Display", 11);
  ui_.Note(L"Only key labels are held in memory for a moment. Nothing is ever written to disk or sent anywhere.", false);
  ui_.Toggle(L"Show keystrokes", s.kvEnabled, L"Installs a keyboard hook only while this is on");
  ui_.Segmented(L"What to show", s.kvMode, {L"Shortcuts only", L"All keys*"});
  PositionRows(L"Vertical position", L"Horizontal position", s.kvPosition);
  ui_.SliderD(L"Size##kv", s.kvSize, 0.6, 2.0, L"\u00D7", 2);
  ui_.SliderI(L"Visible for", s.kvDurationMs, 600, 6000, L" ms");
  ui_.SliderI(L"Max keys on screen", s.kvMaxItems, 1, 8, L"");
  ui_.Toggle(L"Pause typing display in web browsers", s.kvPauseInBrowsers, L"Browsers can't be checked for password fields");
  ui_.Toggle(L"Hide on sign-in / password / payment windows", s.kvSensitiveTitles);
  ui_.Note(L"* \"All keys\" still hides password fields, password managers, excluded apps and sign-in windows.", s.kvMode == 1);
  ui_.CardEnd();

  const auto& user = s.kvExcludedApps;
  ui_.CardBegin(L"Excluded apps (never shown)", 2.0f + static_cast<float>(user.size()));
  ui_.InfoRow(L"Built-in protection", std::to_wstring(BuiltinBlockedApps().size()) + L" password managers, credential prompts, remote tools + more");
  std::string toRemove;
  for (const auto& a : user) if (ui_.RowButton(plat::Widen(a).c_str(), L"Remove", ui::BtnStyle::Ghost, 110)) toRemove = a;
  if (!toRemove.empty()) {
    auto& v = s.kvExcludedApps;
    for (size_t i = 0; i < v.size(); ++i) if (v[i] == toRemove) { v.erase(v.begin() + static_cast<long>(i)); break; }
    ui_.changed = true;
  }
  std::wstring label = fgCountdown_ > 0 ? L"Switch to the app now... " + std::to_wstring(fgCountdown_) : L"Add the app I switch to";
  if (ui_.RowButton(L"Exclude another app", label.c_str(), ui::BtnStyle::Ghost, 230, L"Click, then switch to that app within 3 seconds")) {
    fgCountdown_ = 3;
    SetTimer(hwnd_, kTimerFg, 1000, nullptr);
  }
  ui_.CardEnd();

  ui_.CardBegin(L"Click counter", 5);
  ui_.Toggle(L"Show click counter", s.ctEnabled, L"Only counts; positions and timing are never stored");
  ui_.Toggle(L"Show left / right / middle / double breakdown", s.ctShowButtons);
  PositionRows(L"Counter vertical", L"Counter horizontal", s.ctPosition);
  if (ui_.RowButton(L"Counter", L"Reset to zero", ui::BtnStyle::Ghost, 160)) app_.ResetCounter();
  ui_.CardEnd();
}

void Dashboard::PagePresets() {
  Settings& s = app_.settings();
  ui_.PageTitle(L"Presets & themes", L"Presets store the look only. Shortcuts and system options are never changed.");
  std::vector<std::wstring> names;
  const auto all = app_.AllPresetNames();
  for (auto& n : all) names.push_back(plat::Widen(n));
  int sel = -1;
  for (size_t i = 0; i < all.size(); ++i) if (all[i] == s.activePreset) sel = static_cast<int>(i);
  ui_.CardBegin(L"Presets", (ChipLines(names) * 42.0f + 8.0f) / 48.0f);
  int c = ChipFlow(names, sel);
  ui_.CardEnd();
  if (c >= 0) app_.ApplyPreset(all[static_cast<size_t>(c)]);

  ui_.CardBegin(L"Save current look", 3);
  bool submit = ui_.TextInput(L"Preset name", presetName_, 40, L"e.g. My webinar");
  bool save = ui_.RowButton(L"Save", L"Save preset", ui::BtnStyle::Primary, 150);
  if (submit || save) {
    std::string err;
    if (app_.SaveUserPreset(plat::Narrow(presetName_), &err)) { app_.Toast(L"Preset saved", 2.5); presetName_.clear(); ui_.focusId = 0; }
    else app_.Toast(plat::Widen(err), 6.0);
  }
  bool isUser = !app_.presets().IsBuiltin(s.activePreset) && !s.activePreset.empty();
  std::wstring delLabel = isUser ? L"Delete \"" + plat::Widen(s.activePreset) + L"\"" : L"Delete (select a custom preset)";
  if (ui_.RowButton(L"Remove", delLabel.c_str(), ui::BtnStyle::Danger, 300) && isUser) {
    if (app_.DeleteUserPreset(s.activePreset)) { app_.Toast(L"Preset deleted", 2.5); s.activePreset = "Default"; ui_.changed = true; }
  }
  ui_.CardEnd();

  std::vector<std::wstring> themes;
  for (auto& t : ThemeNames()) themes.push_back(plat::Widen(t));
  ui_.CardBegin(L"Colour themes", (ChipLines(themes) * 42.0f + 8.0f) / 48.0f + 1.0f);
  int t = ChipFlow(themes, -1);
  ui_.Note(L"Applies a colour palette to highlight, ripples, trail and zoom border.");
  ui_.CardEnd();
  if (t >= 0) { ApplyTheme(s, ThemeNames()[static_cast<size_t>(t)]); ui_.changed = true; }
}

void Dashboard::PageShortcuts() {
  ui_.PageTitle(L"Shortcuts", L"Global shortcuts work in every app. Click one, then press the new combination.");
  const auto& defs = HotkeyDefs();
  Settings& s = app_.settings();
  ui_.CardBegin(L"Global shortcuts", static_cast<float>(defs.size()) + 1.0f);
  for (size_t i = 0; i < defs.size(); ++i) {
    bool capturing = captureIndex_ == static_cast<int>(i);
    std::wstring text = capturing ? L"Press keys... (Esc cancels)" : plat::Widen(s.hotkeys.*(defs[i].member));
    bool danger = std::string(defs[i].id) == "emergencyHide";
    if (ui_.RowButton(plat::Widen(defs[i].label).c_str(), text.c_str(), danger ? ui::BtnStyle::Danger : ui::BtnStyle::Ghost, 230, nullptr,
                      app_.HotkeyRegistered(i) ? 1 : 2)) {
      captureIndex_ = capturing ? -1 : static_cast<int>(i);
      SetFocus(hwnd_);
    }
  }
  ui_.Note(L"A red dot means Windows or another app already uses that shortcut. Pick a different one.");
  ui_.CardEnd();
  ui_.CardBegin(L"Drawing-mode keys (active only while drawing)", 4);
  ui_.InfoRow(L"Exit drawing", L"Esc");
  ui_.InfoRow(L"Undo / clear", L"Ctrl+Z  /  Del  (or right-click to undo)");
  ui_.InfoRow(L"Tools", L"1 Pen \u2022 2 Marker \u2022 3 Arrow \u2022 4 Rectangle \u2022 5 Ellipse");
  ui_.InfoRow(L"Colour / size", L"C cycles colours \u2022 [ and ] change size");
  ui_.CardEnd();
}

void Dashboard::PagePrivacy() {
  ui_.PageTitle(L"Privacy & security", L"Designed so you can verify it, not just trust it.");
  ui_.CardBegin(L"What this app does NOT do", 7);
  ui_.InfoRow(L"Network access", L"None. The program contains no networking code");
  ui_.InfoRow(L"Telemetry / analytics / tracking", L"None");
  ui_.InfoRow(L"Automatic updates", L"None. You update manually");
  ui_.InfoRow(L"Administrator rights", L"Not required, not requested");
  ui_.InfoRow(L"Background / hidden processes", L"None. One visible process, tray icon");
  ui_.InfoRow(L"Typed text", L"Never logged, stored or transmitted");
  ui_.InfoRow(L"Clipboard / screen contents", L"Never stored (zoom lens reads pixels only while shown)");
  ui_.CardEnd();
  ui_.CardBegin(L"How keystroke privacy works", 6);
  ui_.Note(L"Default mode shows shortcuts such as Ctrl+C and F5. Plain typing is never displayed.");
  ui_.Note(L"Nothing is shown for password fields, password managers, sign-in or payment windows, or excluded apps.");
  ui_.Note(L"Synthetic keys (auto-type, remote tools) and IME composition are ignored.");
  ui_.Note(L"The keyboard hook exists only while keystroke display is on, and is removed by Emergency hide.");
  ui_.Note(L"Web-page password boxes cannot be detected by any desktop app; browsers are paused for typing by default.", true);
  ui_.Note(L"Verify offline: block the exe in Windows Firewall, or watch it in Resource Monitor (Network tab).");
  ui_.CardEnd();
  ui_.CardBegin(L"Local files", 3);
  ui_.InfoRow(L"Settings", app_.paths().settingsFile.wstring());
  ui_.InfoRow(L"Presets", app_.paths().presetsDir.wstring());
  ui_.InfoRow(L"Log (events/errors only)", app_.paths().logFile.wstring());
  ui_.CardEnd();
}

void Dashboard::PageSettings() {
  Settings& s = app_.settings();
  ui_.PageTitle(L"Settings", L"System behaviour, appearance and data location.");
  ui_.CardBegin(L"General", 8);
  if (app_.paths().portable) ui_.Note(L"Portable mode: no registry entries are ever written, so Start with Windows is unavailable.");
  else ui_.Toggle(L"Start with Windows", s.startWithWindows, L"Adds a per-user startup entry (HKCU). No admin needed");
  ui_.Toggle(L"Start hidden in the tray", s.startHidden);
  ui_.Toggle(L"Hide this dashboard from screen capture / OBS", s.hideDashboardFromCapture, L"Keeps your settings window off streams");
  ui_.Segmented(L"Dashboard theme", s.uiTheme, {L"Dark", L"Light"});
  ui_.Segmented(L"Closing this window", s.closeAction, {L"Ask", L"Keep in tray", L"Exit"});
  if (ui_.RowButton(L"Quit the application", L"Exit Private Cursor Studio", ui::BtnStyle::Danger, 240, L"Also: Ctrl+Alt+Q, tray menu, or run the program with --quit")) PostMessageW(hwnd_, WM_PCS_ACTION, ACT_EXIT, 0);
  ui_.SliderI(L"Maximum frame rate", s.maxFps, 20, 144, L" fps");
  ui_.Note(L"Lower the frame rate if you notice any load on very high-resolution displays.");
  ui_.CardEnd();

  ui_.CardBegin(L"Data", 5);
  ui_.InfoRow(L"Mode", app_.paths().portable ? L"Portable (data next to the program)" : L"Installed (per-user data folder)");
  ui_.InfoRow(L"Folder", app_.paths().dataDir.wstring());
  if (ui_.RowButton(L"Open data folder", L"Open", ui::BtnStyle::Ghost, 130)) ShellExecuteW(nullptr, L"open", app_.paths().dataDir.wstring().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
  if (ui_.RowButton(L"Open log file", L"Open", ui::BtnStyle::Ghost, 130)) ShellExecuteW(nullptr, L"open", app_.paths().logFile.wstring().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
  if (ui_.RowButton(L"Reset everything", L"Reset all settings", ui::BtnStyle::Danger, 190)) PostMessageW(hwnd_, WM_PCS_ACTION, ACT_RESET, 0);
  ui_.CardEnd();

  ui_.CardBegin(L"About", 5);
  ui_.InfoRow(L"Version", L"1.2.0");
  { wchar_t b[96]; swprintf(b, 96, L"%.0f fps  \u2022  %.2f ms CPU per frame", app_.renderFps(), app_.renderMs()); ui_.InfoRow(L"Render engine", b); }
  ui_.InfoRow(L"Monitors detected", std::to_wstring(app_.monitorCount()));
  ui_.Note(L"OBS: add a \"Display Capture\" source to include the overlays. Window/Game Capture cannot see them.");
  ui_.Note(L"Overlays cannot appear above exclusive-fullscreen games. Use borderless/windowed mode.", true);
  ui_.CardEnd();
}

}  // namespace pcs
