#include "lxapp.hpp"

#include <X11/XKBlib.h>
#include <X11/Xatom.h>
#include <X11/cursorfont.h>
#include <X11/keysym.h>
#include <limits.h>
#include <signal.h>
#include <time.h>
#include <unistd.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>

#include "../core/hotkey.hpp"
#include "../core/util.hpp"
#include "../core/vk.hpp"
#include "draw.hpp"
#include "keymap.hpp"
#include "panel.hpp"

namespace pcs::lx {

extern volatile sig_atomic_t g_quitSignal, g_panelSignal;

namespace {
constexpr int kMaxRipples = 10;
const char* kToolNames[] = {"Pen", "Highlighter", "Arrow", "Rectangle", "Ellipse"};
const uint32_t kPenColors[] = {0xFF453A, 0xFFD60A, 0x30D158, 0x0A84FF, 0xFFFFFF, 0x000000};
bool g_grabError = false;
int GrabErrorHandler(Display*, XErrorEvent* e) {
  if (e->error_code == BadAccess) g_grabError = true;
  return 0;
}
inline int RoundI(double v) { return static_cast<int>(std::lround(v)); }
}  // namespace

// ---------------------------------------------------------------- platform helpers
double NowSec() {
  timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return static_cast<double>(ts.tv_sec) + static_cast<double>(ts.tv_nsec) * 1e-9;
}

static fs::path g_logFile;
void Log(const char* fmt, ...) {
  if (g_logFile.empty()) return;
  char msg[512];
  va_list ap;
  va_start(ap, fmt);
  std::vsnprintf(msg, sizeof msg, fmt, ap);
  va_end(ap);
  if (FILE* f = std::fopen(g_logFile.c_str(), "ab")) {
    time_t t = time(nullptr);
    tm lt;
    localtime_r(&t, &lt);
    std::fprintf(f, "%04d-%02d-%02d %02d:%02d:%02d %s\n", lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday, lt.tm_hour, lt.tm_min, lt.tm_sec, msg);
    std::fclose(f);
  }
}

Paths ResolvePaths() {
  Paths p;
  char buf[PATH_MAX];
  ssize_t n = readlink("/proc/self/exe", buf, sizeof buf - 1);
  fs::path exe = n > 0 ? fs::path(std::string(buf, static_cast<size_t>(n))) : fs::path("private-cursor-studio");
  p.exeDir = exe.parent_path();
  std::error_code ec;
  p.portable = fs::exists(p.exeDir / "portable.flag", ec);
  if (p.portable) p.dataDir = p.exeDir / "data";
  else {
    const char* xdg = std::getenv("XDG_CONFIG_HOME");
    const char* home = std::getenv("HOME");
    fs::path base = (xdg && *xdg) ? fs::path(xdg) : fs::path(home ? home : "/tmp") / ".config";
    p.dataDir = base / "PrivateCursorStudio";
  }
  fs::create_directories(p.dataDir, ec);
  p.settingsFile = p.dataDir / "settings.json";
  p.presetsDir = p.dataDir / "presets";
  p.logFile = p.dataDir / "app.log";
  return p;
}

// ---------------------------------------------------------------- lifecycle
LxApp::LxApp() {}
LxApp::~LxApp() {}

void LxApp::LoadAll() {
  paths_ = ResolvePaths();
  g_logFile = paths_.logFile;
  presets_.reset(new PresetStore(paths_.presetsDir));
  LoadResult lr = LoadSettingsFile(paths_.settingsFile, s_);
  if (lr.status == LoadStatus::Corrupt) Log("settings corrupt (%s): defaults restored, old file kept as .corrupt", lr.message.c_str());
  s_.startWithWindows = !paths_.portable && autostart();
}

bool LxApp::autostart() const {
  const char* home = std::getenv("HOME");
  std::error_code ec;
  return home && fs::exists(fs::path(home) / ".config/autostart/private-cursor-studio.desktop", ec);
}

void LxApp::SetAutostart(bool on) {
  const char* home = std::getenv("HOME");
  if (!home || paths_.portable) return;
  fs::path dir = fs::path(home) / ".config/autostart", f = dir / "private-cursor-studio.desktop";
  std::error_code ec;
  if (!on) { fs::remove(f, ec); return; }
  fs::create_directories(dir, ec);
  char buf[PATH_MAX];
  ssize_t n = readlink("/proc/self/exe", buf, sizeof buf - 1);
  std::string exe = n > 0 ? std::string(buf, static_cast<size_t>(n)) : "private-cursor-studio";
  std::ofstream o(f);
  o << "[Desktop Entry]\nType=Application\nName=Private Cursor Studio\nExec=\"" << exe << "\" --minimized\nTerminal=false\nX-GNOME-Autostart-enabled=true\n";
}

int LxApp::Run(bool force, bool startHidden) {
  LoadAll();
  if (!OpenX(x_, nullptr)) {
    std::fprintf(stderr, "Private Cursor Studio: cannot open the X11 display. It needs an X11 session (Wayland desktops: log in with \"X11\"/\"Xorg\").\n");
    return 2;
  }
  XSetErrorHandler(GrabErrorHandler);
  overlaysAllowed_ = x_.argb && (x_.compositor || force);
  if (!x_.argb) std::fprintf(stderr, "No 32-bit ARGB visual available: transparent overlays are impossible on this X server.\n");
  else if (!x_.compositor && !force)
    std::fprintf(stderr, "No compositing manager detected. Overlays are disabled to avoid opaque boxes on screen. Enable desktop compositing, or run with --force.\n");
  if (overlaysAllowed_) {
    bool ok = hl_.Create(x_) && trailS_.Create(x_) && hole_.Create(x_) && dim_.Create(x_) && keysS_.Create(x_) && counterS_.Create(x_) &&
              hintS_.Create(x_) && ann_s_.Create(x_);
    if (!ok) { overlaysAllowed_ = false; std::fprintf(stderr, "Could not create overlay windows.\n"); }
  }
  RefreshMonitors();
  panel_.reset(new Panel(*this, x_));
  panel_->Create();
  GrabHotkeys();
  Push();
  if (!startHidden || !s_.firstRunDone) panel_->Show();
  if (!s_.firstRunDone) { s_.firstRunDone = true; dirtySave_ = true; lastEdit_ = NowSec(); }
  Log("start (portable=%d, compositor=%d, overlays=%d)", paths_.portable ? 1 : 0, x_.compositor ? 1 : 0, overlaysAllowed_ ? 1 : 0);

  double last = NowSec(), fpsT = last;
  int fpsN = 0;
  while (!quit_ && !g_quitSignal) {
    const double t0 = NowSec();
    if (g_panelSignal || showPanel_) { g_panelSignal = 0; showPanel_ = false; panel_->Show(); }
    HandleXEvents();
    bool need = false;
    try { need = Frame(t0, (std::min)(0.25, t0 - last)); } catch (const std::exception& e) { Log("frame exception: %s", e.what()); }
    last = t0;
    if (dirtySave_ && !presentation_ && t0 - lastEdit_ > 0.6) SaveNow();
    panel_->Tick(t0);
    XFlush(x_.dpy);
    const double minDt = 1.0 / (std::max)(20, s_.maxFps);
    double sleepFor = need ? minDt - (NowSec() - t0) : 0.008;
    if (need) {
      ++fpsN;
      if (t0 - fpsT >= 1.0) { fps_ = fpsN / (t0 - fpsT); fpsN = 0; fpsT = t0; }
    }
    if (sleepFor > 0) {
      timespec ts;
      ts.tv_sec = 0;
      ts.tv_nsec = static_cast<long>(sleepFor * 1e9);
      nanosleep(&ts, nullptr);
    }
    if (need) { const double iv = NowSec() - t0; if (iv < 0.1) avgInterval_ += (iv - avgInterval_) * 0.1; }
  }
  Log("shutting down");
  UngrabHotkeys();
  GrabDrawKeys(false);
  if (presentation_) { ApplyLook(s_, presBackup_); s_.masterEnabled = presBackup_.masterEnabled; presentation_ = false; }
  SaveNow();
  panel_.reset();
  rip_.clear();
  hl_.Destroy(); trailS_.Destroy(); hole_.Destroy(); dim_.Destroy(); keysS_.Destroy(); counterS_.Destroy(); hintS_.Destroy(); ann_s_.Destroy();
  CloseX(x_);
  Log("stopped");
  return 0;
}

void LxApp::SaveNow() {
  std::string err;
  if (!SaveSettingsFile(paths_.settingsFile, s_, &err)) Log("settings save failed: %s", err.c_str());
  else dirtySave_ = false;
}

void LxApp::Push() { ++sv_; dirty_ = true; }

void LxApp::OnSettingsEdited() {
  if (!paths_.portable && s_.startWithWindows != autostart()) SetAutostart(s_.startWithWindows);
  if (paths_.portable) s_.startWithWindows = false;
  if (!Master() && draw_) ToggleDraw();
  dirtySave_ = true;
  lastEdit_ = NowSec();
  Push();
}

// ---------------------------------------------------------------- monitors
void LxApp::RefreshMonitors() {
  mons_.clear();
  if (FILE* p = popen("xrandr --listmonitors 2>/dev/null", "r")) {  // optional: falls back to the whole screen
    char line[512];
    while (std::fgets(line, sizeof line, p)) {
      char* tok = std::strtok(line, " \t\n");
      while (tok) {
        int w, h, x, y;
        if (std::strchr(tok, '/') && std::strchr(tok, '+') && std::sscanf(tok, "%d/%*d" "x" "%d/%*d+%d+%d", &w, &h, &x, &y) == 4 && w > 0 && h > 0)
          mons_.push_back({x, y, x + w, y + h});
        tok = std::strtok(nullptr, " \t\n");
      }
    }
    pclose(p);
  }
  if (mons_.empty()) mons_.push_back(x_.screen);
  virt_ = RectI{};
  for (auto& m : mons_) virt_ = Union(virt_, m);
  virt_ = Union(virt_, x_.screen);  // windows live in screen coordinates
  lastMonitors_ = NowSec();
}

int LxApp::MonitorAt(int x, int y) const {
  for (size_t i = 0; i < mons_.size(); ++i) if (mons_[i].contains(x, y)) return static_cast<int>(i);
  return 0;
}
RectI LxApp::CursorMonitor() const { return mons_.empty() ? virt_ : mons_[static_cast<size_t>(cursorMon_)]; }
RectI LxApp::EffectArea() const { return s_.monitorMode == static_cast<int>(MonitorMode::All) ? virt_ : CursorMonitor(); }

// ---------------------------------------------------------------- hotkeys
void LxApp::GrabKeyEverywhere(KeySym ks, unsigned mods, bool on) {
  KeyCode kc = XKeysymToKeycode(x_.dpy, ks);
  if (!kc) return;
  const unsigned locks[] = {0, LockMask, Mod2Mask, LockMask | Mod2Mask};  // CapsLock / NumLock must not break shortcuts
  for (unsigned l : locks) {
    if (on) XGrabKey(x_.dpy, kc, mods | l, x_.root, False, GrabModeAsync, GrabModeAsync);
    else XUngrabKey(x_.dpy, kc, mods | l, x_.root);
  }
}

void LxApp::GrabHotkeys() {
  UngrabHotkeys();
  for (const auto& d : HotkeyDefs()) {
    auto hk = ParseHotkey(s_.hotkeys.*(d.member));
    if (!hk) continue;
    KeySym ks = VkToKeysym(hk->vk);
    if (!ks) continue;
    g_grabError = false;
    GrabKeyEverywhere(ks, ModsToX(hk->mods), true);
    XSync(x_.dpy, False);
    if (g_grabError) Log("shortcut %s could not be grabbed (used by the desktop?)", (s_.hotkeys.*(d.member)).c_str());
    else grabbed_.push_back({ks, ModsToX(hk->mods)});
  }
}

void LxApp::UngrabHotkeys() {
  for (auto& g : grabbed_) GrabKeyEverywhere(g.first, g.second, false);
  grabbed_.clear();
}

void LxApp::GrabDrawKeys(bool on) {
  if (on == drawKeysOn_) return;
  struct K { KeySym ks; unsigned mods; };
  const K keys[] = {{XK_Escape, 0}, {XK_z, ControlMask}, {XK_Delete, 0}, {XK_1, 0}, {XK_2, 0}, {XK_3, 0}, {XK_4, 0}, {XK_5, 0},
                    {XK_c, 0}, {XK_bracketleft, 0}, {XK_bracketright, 0}};
  for (const auto& k : keys) GrabKeyEverywhere(k.ks, k.mods, on);
  drawKeysOn_ = on;
  XSync(x_.dpy, False);
}

void LxApp::OnHotkey(KeySym ks, unsigned state) {
  state &= (ControlMask | Mod1Mask | ShiftMask | Mod4Mask);
  if (drawKeysOn_ && (state == 0 || state == ControlMask)) { OnDrawKey(ks, state); return; }
  for (const auto& d : HotkeyDefs()) {
    auto hk = ParseHotkey(s_.hotkeys.*(d.member));
    if (!hk || VkToKeysym(hk->vk) != ks || ModsToX(hk->mods) != state) continue;
    const std::string which = d.id;
    if (which == "quitApp") { quit_ = true; return; }
    if (which == "emergencyHide") { TogglePanic(); return; }
    if (panic_) return;
    if (which == "toggleEffects") { s_.masterEnabled = !s_.masterEnabled; OnSettingsEdited(); }
    else if (which == "toggleSpotlight") { s_.spEnabled = !s_.spEnabled; OnSettingsEdited(); }
    else if (which == "toggleKeys") { s_.kvEnabled = !s_.kvEnabled; OnSettingsEdited(); }
    else if (which == "toggleDraw") ToggleDraw();
    else if (which == "clearDrawing") { ann_.Clear(); dirty_ = true; }
    else if (which == "togglePresentation") TogglePresentation();
    else if (which == "resetCounter") ResetCounter();
    else if (which == "showDashboard") { if (panel_) panel_->Show(); }
    // zoom lens shortcuts are accepted but the lens itself is not available on Linux (see README)
    return;
  }
}

void LxApp::OnDrawKey(KeySym ks, unsigned state) {
  switch (ks) {
    case XK_Escape: ToggleDraw(); return;
    case XK_z: ann_.Undo(); break;
    case XK_Delete: ann_.Clear(); break;
    case XK_1: case XK_2: case XK_3: case XK_4: case XK_5: s_.dwTool = static_cast<int>(ks - XK_1); break;
    case XK_c: {
      size_t n = sizeof kPenColors / sizeof kPenColors[0], idx = 0;
      for (size_t i = 0; i < n; ++i) if (kPenColors[i] == s_.dwColor) idx = i + 1;
      s_.dwColor = kPenColors[idx % n];
      break;
    }
    case XK_bracketleft: (s_.dwTool == 1 ? s_.dwHlWidth : s_.dwWidth) = (std::max)(1.0, (s_.dwTool == 1 ? s_.dwHlWidth : s_.dwWidth) - 1.0); break;
    case XK_bracketright: (s_.dwTool == 1 ? s_.dwHlWidth : s_.dwWidth) = (std::min)(s_.dwTool == 1 ? 80.0 : 40.0, (s_.dwTool == 1 ? s_.dwHlWidth : s_.dwWidth) + 1.0); break;
    default: break;
  }
  (void)state;
  dirtySave_ = true;
  lastEdit_ = NowSec();
  Push();
}

void LxApp::HandleXEvents() {
  while (XPending(x_.dpy)) {
    XEvent ev;
    XNextEvent(x_.dpy, &ev);
    switch (ev.type) {
      case KeyPress: {
        KeySym ks = XkbKeycodeToKeysym(x_.dpy, static_cast<KeyCode>(ev.xkey.keycode), 0, 0);
        OnHotkey(ks, ev.xkey.state);
        break;
      }
      case ButtonPress: case ButtonRelease: case MotionNotify:
        if (ev.xany.window == ann_s_.window()) {
          int x = (ev.type == MotionNotify ? ev.xmotion.x : ev.xbutton.x) + ann_s_.rect().l;
          int y = (ev.type == MotionNotify ? ev.xmotion.y : ev.xbutton.y) + ann_s_.rect().t;
          int type = ev.type == MotionNotify ? 0 : (ev.type == ButtonPress ? 1 : 2);
          if (type) type |= (ev.xbutton.button == Button1 ? 0 : ev.xbutton.button == Button3 ? 0x10 : 0x20);
          OnDrawMouse(type, x, y);
          break;
        }
        [[fallthrough]];
      default:
        if (panel_ && panel_->Owns(ev.xany.window)) panel_->Handle(ev);
        break;
    }
  }
}

// type: 0 move, 1 press, 2 release; |0x10 = right button, |0x20 = other
void LxApp::OnDrawMouse(int type, int x, int y) {
  if (!draw_) return;
  const double now = NowSec();
  const PointF p{static_cast<double>(x), static_cast<double>(y)};
  const bool right = (type & 0x10) != 0, other = (type & 0x20) != 0;
  const int base = type & 0x0F;
  const double width = s_.dwTool == 1 ? s_.dwHlWidth : s_.dwWidth;
  if (other) return;
  if (base == 1 && !right) ann_.Begin(static_cast<Tool>(s_.dwTool), s_.dwColor, width, p, now);
  else if (base == 1 && right) { if (ann_.drawing()) ann_.End(now); ann_.Undo(); }
  else if (base == 0) { if (ann_.drawing()) ann_.Add(p); }
  else if (base == 2 && !right) { if (ann_.drawing()) { ann_.Add(p); ann_.End(now); } }
  dirty_ = true;
}

// ---------------------------------------------------------------- toggles
void LxApp::ToggleDraw() {
  if (!draw_ && !Master()) return;
  draw_ = !draw_;
  GrabDrawKeys(draw_);
  if (!draw_ && ann_.drawing()) ann_.End(NowSec());
  if (draw_ && panel_) panel_->Hide();
  Push();
}

void LxApp::TogglePanic() {
  panic_ = !panic_;
  if (panic_) {
    if (draw_) ToggleDraw();
    ripples_.Clear(); trail_.Clear(); keys_.Clear();
    if (panel_) panel_->Hide();
    Log("emergency hide ON");
  } else Log("emergency hide OFF");
  Push();
}

void LxApp::TogglePresentation() {
  if (!presentation_) {
    presBackup_ = s_;
    presentation_ = true;
    presets_->Load("Presentation", s_);
    s_.masterEnabled = true;
    if (panel_) panel_->Hide();
  } else {
    ApplyLook(s_, presBackup_);
    s_.masterEnabled = presBackup_.masterEnabled;
    presentation_ = false;
  }
  OnSettingsEdited();
  dirtySave_ = !presentation_;
}

void LxApp::ApplyPreset(const std::string& name) {
  if (presets_->Load(name, s_)) { s_.activePreset = name; OnSettingsEdited(); }
}

std::vector<std::string> LxApp::AllPresetNames() {
  std::vector<std::string> v = BuiltinPresetNames();
  for (auto& n : presets_->UserPresetNames()) v.push_back(n);
  return v;
}

// ---------------------------------------------------------------- input polling
ForegroundInfo LxApp::Foreground() {
  static double cacheT = 0;
  static ForegroundInfo cache;
  const double now = NowSec();
  if (now - cacheT < 0.3) return cache;
  cacheT = now;
  cache = ForegroundInfo();
  cache.unknown = true;
  Atom act = XInternAtom(x_.dpy, "_NET_ACTIVE_WINDOW", False);
  Atom type; int fmt; unsigned long n, after; unsigned char* data = nullptr;
  if (XGetWindowProperty(x_.dpy, x_.root, act, 0, 1, False, XA_WINDOW, &type, &fmt, &n, &after, &data) != Success || !data || n == 0) {
    if (data) XFree(data);
    return cache;
  }
  Window w = *reinterpret_cast<Window*>(data);
  XFree(data);
  data = nullptr;
  if (!w) return cache;
  Atom pidA = XInternAtom(x_.dpy, "_NET_WM_PID", False);
  long pid = 0;
  if (XGetWindowProperty(x_.dpy, w, pidA, 0, 1, False, XA_CARDINAL, &type, &fmt, &n, &after, &data) == Success && data && n > 0)
    pid = static_cast<long>(*reinterpret_cast<unsigned long*>(data));
  if (data) { XFree(data); data = nullptr; }
  std::string comm;
  if (pid > 0) {
    std::ifstream f("/proc/" + std::to_string(pid) + "/comm");
    std::getline(f, comm);
  }
  if (comm.empty()) return cache;  // cannot identify the app => treat as sensitive
  cache.exeLower = ToLowerAscii(comm) + ".exe";  // the shared privacy lists use the Windows naming ("firefox.exe")
  Atom nameA = XInternAtom(x_.dpy, "_NET_WM_NAME", False), utf8 = XInternAtom(x_.dpy, "UTF8_STRING", False);
  if (XGetWindowProperty(x_.dpy, w, nameA, 0, 256, False, utf8, &type, &fmt, &n, &after, &data) == Success && data) {
    cache.titleLower = ToLowerAscii(std::string(reinterpret_cast<char*>(data), n));
    XFree(data);
  }
  cache.unknown = false;
  return cache;
}

void LxApp::PollPointer(double now) {
  Window rw, cw; int rx, ry, wx, wy; unsigned mask;
  if (!XQueryPointer(x_.dpy, x_.root, &rw, &cw, &rx, &ry, &wx, &wy, &mask)) return;
  rawCur_ = {static_cast<double>(rx), static_cast<double>(ry)};
  struct B { unsigned bit; Button b; bool* held; } bs[] = {{Button1Mask, Button::Left, &l_}, {Button3Mask, Button::Right, &r_}, {Button2Mask, Button::Middle, &m_}};
  for (auto& b : bs) {
    const bool was = (prevMask_ & b.bit) != 0, is = (mask & b.bit) != 0;
    if (is && !was) {
      *b.held = true;
      lastActivity_ = now;
      if (!draw_) {
        if (s_.rpEnabled) ripples_.Add(rx, ry, b.b, now);
        counter_.OnClick(b.b, now, rx, ry, 0.5);
        ++counterVer_;
      }
      dirty_ = true;
    } else if (!is && was) { *b.held = false; dirty_ = true; }
  }
  prevMask_ = mask;
}

void LxApp::PollKeyboard(double now) {
  char keys[32];
  XQueryKeymap(x_.dpy, keys);
  KeyPolicy pol;
  pol.mode = static_cast<KeyMode>(s_.kvMode);
  pol.pauseInBrowsers = s_.kvPauseInBrowsers;
  pol.sensitiveTitles = s_.kvSensitiveTitles;
  for (auto& a : s_.kvExcludedApps) pol.excludedApps.push_back(ToLowerAscii(a));
  auto down = [&](const char* k, int kc) { return (k[kc / 8] >> (kc % 8)) & 1; };
  KeyEvent base;
  for (int kc = 8; kc < 256; ++kc) {
    if (!down(keys, kc)) continue;
    unsigned v = KeysymToVk(XkbKeycodeToKeysym(x_.dpy, static_cast<KeyCode>(kc), 0, 0));
    if (v == vk::LShift || v == vk::RShift) base.shift = true;
    else if (v == vk::LControl || v == vk::RControl) base.ctrl = true;
    else if (v == vk::LMenu || v == vk::RMenu) base.alt = true;
    else if (v == vk::LWin || v == vk::RWin) base.win = true;
  }
  bool any = false;
  for (int kc = 8; kc < 256; ++kc) {
    if (!down(keys, kc) || down(prevKeys_, kc)) continue;
    any = true;
    unsigned v = KeysymToVk(XkbKeycodeToKeysym(x_.dpy, static_cast<KeyCode>(kc), 0, 0));
    if (!v || IsModifierKey(v)) continue;
    KeyEvent ev = base;
    ev.vk = v;
    // Privacy gate: nothing is looked at until the key passes the shared policy (text keys are dropped in shortcuts-only mode).
    auto label = DescribeKey(ev, Foreground(), pol);
    if (label) { keys_.Add(*label, now, static_cast<size_t>(s_.kvMaxItems)); dirty_ = true; }
  }
  (void)any;
  std::memcpy(prevKeys_, keys, sizeof keys);
}

// ---------------------------------------------------------------- one frame
bool LxApp::Frame(double now, double dt) {
  if (now - lastMonitors_ > 10.0) RefreshMonitors();
  const bool master = Master();
  if (!master || !overlaysAllowed_) {
    if (!hidden_) { HideAll(); hidden_ = true; }
    dirty_ = false;
    return false;
  }
  if (hidden_) { hidden_ = false; dirty_ = true; haveCursor_ = false; }
  PollPointer(now);
  if (s_.kvEnabled && !draw_) PollKeyboard(now); else std::memset(prevKeys_, 0, sizeof prevKeys_);

  const PointF cur = rawCur_;
  const bool moved = !haveCursor_ || std::fabs(cur.x - lastCur_.x) > 0.01 || std::fabs(cur.y - lastCur_.y) > 0.01;
  if (!haveCursor_) { smooth_ = cur; pred_.Reset(); }
  haveCursor_ = true;
  lastCur_ = cur;
  pred_.Update(cur.x, cur.y, now);
  const PointF target = s_.hlPredict ? pred_.Predict(Clamp(avgInterval_, 0.004, 0.025)) : cur;
  const PointF prevSmooth = smooth_;
  smooth_ = SmoothFollow(smooth_, target, dt, s_.hlSmoothing);
  const bool smoothMoving = std::fabs(smooth_.x - prevSmooth.x) > 0.01 || std::fabs(smooth_.y - prevSmooth.y) > 0.01 ||
                            std::fabs(smooth_.x - target.x) > 0.3 || std::fabs(smooth_.y - target.y) > 0.3;
  cursorMon_ = MonitorAt(static_cast<int>(cur.x), static_cast<int>(cur.y));

  if (moved || l_ || r_ || m_ || dirty_) lastActivity_ = now;
  if (s_.trEnabled && moved) trail_.Add(cur.x, cur.y, now);
  ripples_.Prune(now, RippleDurationSec(s_));
  trail_.Prune(now, TrailLifeSec(s_));
  keys_.Prune(now, s_.kvDurationMs / 1000.0);
  if (ann_.PruneFaded(now, s_.dwFadeSeconds)) dirty_ = true;

  const double idle = now - lastActivity_;
  fade_ = IdleFade(idle, s_.hlIdleHideSec);
  const bool idleFading = s_.hlIdleHideSec > 0 && idle >= s_.hlIdleHideSec && idle <= s_.hlIdleHideSec + 0.8;
  const bool pulsing = s_.hlEnabled && fade_ > 0.003 && ((s_.hlPulse && !l_ && !r_ && !m_) || s_.hlStyle == static_cast<int>(HighlightStyle::Dashed));
  const bool annFading = s_.dwFadeSeconds > 0 && !ann_.empty();
  const bool need = dirty_ || moved || smoothMoving || !ripples_.empty() || !trail_.empty() || !keys_.empty() || pulsing || annFading ||
                    idleFading || ann_.drawing();
  const bool render = need || prevNeed_;
  prevNeed_ = need;
  if (render) {
    UpdateAnnotations(now);
    UpdateSpotlight();
    UpdateTrail(now);
    UpdateRipples(now);
    UpdateHighlight(now);
    UpdateHud(now);
    dirty_ = false;
  }
  if (now - lastRaise_ > 2.0) { lastRaise_ = now; RaiseAll(); }
  return need;
}

void LxApp::HideAll() {
  hl_.Hide(); trailS_.Hide(); hole_.Hide(); dim_.Hide(); keysS_.Hide(); counterS_.Hide(); hintS_.Hide(); ann_s_.Hide();
  for (auto& r : rip_) r->Hide();
  hlSig_ = holeSig_ = dimSig_ = counterSig_ = hintSig_ = 0;
  spotOn_ = false;
}

void LxApp::RaiseAll() {
  dim_.Raise(); hole_.Raise(); ann_s_.Raise(); trailS_.Raise();
  for (auto& r : rip_) r->Raise();
  hl_.Raise(); keysS_.Raise(); counterS_.Raise(); hintS_.Raise();
}

void LxApp::UpdateHighlight(double now) {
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
    if (cairo_t* cr = hl_.Begin(rc)) { DrawHighlight(cr, s_, cx, cy, now, l_, r_, m_, fade_); hl_.Commit(); hlSig_ = sig; }
  } else hl_.MoveTo(rc.l, rc.t);
}

void LxApp::UpdateRipples(double now) {
  size_t used = 0;
  if (s_.rpEnabled) {
    const auto& items = ripples_.items();
    const RectI area = EffectArea();
    for (size_t i = items.size(); i-- > 0 && used < static_cast<size_t>(kMaxRipples);) {
      const Ripple& r = items[i];
      if (s_.monitorMode != static_cast<int>(MonitorMode::All) && !area.contains(static_cast<int>(r.x), static_cast<int>(r.y))) continue;
      if (RippleSet::Progress(r, now, RippleDurationSec(s_)) >= 1.0) continue;
      while (rip_.size() <= used) {
        std::unique_ptr<XSprite> sp(new XSprite());
        if (!sp->Create(x_)) return;
        rip_.push_back(std::move(sp));
      }
      if (cairo_t* cr = rip_[used]->Begin(RippleBounds(s_, r))) { DrawRipple(cr, s_, r, now); rip_[used]->Commit(); ++used; }
    }
  }
  for (size_t i = used; i < rip_.size(); ++i) rip_[i]->Hide();
}

void LxApp::UpdateTrail(double now) {
  if (!s_.trEnabled || trail_.points().size() < 2) { trailS_.Hide(); return; }
  const RectI b = Intersect(TrailBounds(s_, trail_), EffectArea());
  if (b.empty()) { trailS_.Hide(); return; }
  if (cairo_t* cr = trailS_.Begin(b)) { DrawTrail(cr, s_, trail_, now); trailS_.Commit(); }
}

void LxApp::UpdateSpotlight() {
  if (!s_.spEnabled) {
    if (spotOn_) { dim_.Hide(); hole_.Hide(); dimSig_ = holeSig_ = 0; spotOn_ = false; }
    return;
  }
  spotOn_ = true;
  const RectI area = EffectArea();
  const int cx = RoundI(smooth_.x), cy = RoundI(smooth_.y);
  const int h = static_cast<int>(std::ceil(s_.spRadius * (1.0 + s_.spFeather))) + 2;
  const RectI sq = Intersect(RectI{cx - h, cy - h, cx + h, cy + h}, area);
  // One full-screen dimming window, painted once; its visible shape (4 rectangles around the hole) is what moves.
  const unsigned long long dsig = (sv_ * 2246822519ull) ^ (static_cast<unsigned long long>(virt_.w()) << 20) ^ virt_.h();
  if (dsig != dimSig_ || !dim_.visible()) {
    if (cairo_t* cr = dim_.Begin(virt_)) {
      cairo_set_operator(cr, CAIRO_OPERATOR_SOURCE);
      SetRgba(cr, s_.spColor, s_.spDim * s_.opacity);
      cairo_paint(cr);
      dim_.Commit();
      dimSig_ = dsig;
    }
  }
  RectI strip[4];
  if (sq.empty()) strip[0] = area;
  else {
    strip[0] = RectI{area.l, area.t, area.r, sq.t};
    strip[1] = RectI{area.l, sq.b, area.r, area.b};
    strip[2] = RectI{area.l, sq.t, sq.l, sq.b};
    strip[3] = RectI{sq.r, sq.t, area.r, sq.b};
  }
  XRectangle rects[4];
  int n = 0;
  for (const auto& r : strip) {
    if (r.empty()) continue;
    rects[n++] = XRectangle{static_cast<short>(r.l - virt_.l), static_cast<short>(r.t - virt_.t), static_cast<unsigned short>(r.w()), static_cast<unsigned short>(r.h())};
  }
  dim_.SetShape(rects, n);
  if (sq.empty()) { hole_.Hide(); holeSig_ = 0; return; }
  const unsigned long long sig = (sv_ * 2654435761ull) ^ (static_cast<unsigned long long>(sq.w()) << 20) ^ (static_cast<unsigned long long>(sq.h()) << 36) ^
                                 (static_cast<unsigned long long>(cx - sq.l) << 4) ^ (static_cast<unsigned long long>(cy - sq.t) << 48);
  if (sig != holeSig_ || !hole_.visible()) {
    if (cairo_t* cr = hole_.Begin(sq)) { DrawSpotHole(cr, s_, cx, cy); hole_.Commit(); holeSig_ = sig; }
  } else hole_.MoveTo(sq.l, sq.t);
}

std::string LxApp::DrawHintText() const {
  char buf[256];
  std::snprintf(buf, sizeof buf, "DRAW  |  %s  |  %.0f px      Esc exit   Ctrl+Z undo   Del clear   1-5 tools   C colour   [ ] size   right-click undo",
                kToolNames[Clamp(s_.dwTool, 0, 4)], s_.dwTool == 1 ? s_.dwHlWidth : s_.dwWidth);
  return buf;
}

void LxApp::UpdateHud(double now) {
  const RectI mon = CursorMonitor();
  const unsigned long long monSig = (static_cast<unsigned long long>(static_cast<unsigned>(mon.l)) << 32) ^ static_cast<unsigned>(mon.t);
  if (s_.kvEnabled && !keys_.empty()) {
    const RectI b = Intersect(KeyBarBounds(s_, mon), mon);
    if (!b.empty()) if (cairo_t* cr = keysS_.Begin(b)) { DrawKeyLabels(cr, s_, keys_, now, mon); keysS_.Commit(); }
  } else keysS_.Hide();
  if (s_.ctEnabled) {
    const unsigned long long sig = (sv_ * 40503ull) ^ (counterVer_ << 24) ^ monSig;
    if (sig != counterSig_ || !counterS_.visible()) {
      const RectI b = Intersect(CounterBounds(s_, mon), mon);
      if (!b.empty()) if (cairo_t* cr = counterS_.Begin(b)) { DrawCounter(cr, s_, counter_, mon); counterS_.Commit(); counterSig_ = sig; }
    }
  } else { counterS_.Hide(); counterSig_ = 0; }
  if (draw_ && s_.dwHint) {
    const unsigned long long sig = (sv_ * 69069ull) ^ monSig ^ (static_cast<unsigned long long>(s_.dwTool) << 8);
    if (sig != hintSig_ || !hintS_.visible()) {
      const RectI b = Intersect(HintBounds(mon), mon);
      if (!b.empty()) if (cairo_t* cr = hintS_.Begin(b)) { DrawHint(cr, s_, DrawHintText(), s_.dwColor, mon); hintS_.Commit(); hintSig_ = sig; }
    }
  } else { hintS_.Hide(); hintSig_ = 0; }
}

void LxApp::UpdateAnnotations(double now) {
  const bool show = draw_ || !ann_.empty();
  if (!show) { ann_s_.Hide(); ann_s_.SetInteractive(false, 0); return; }
  if (cairo_t* cr = ann_s_.Begin(virt_)) {
    for (const auto& st : ann_.strokes()) DrawStroke(cr, st, Annotations::Alpha(st, now, s_.dwFadeSeconds) * s_.opacity);
    ann_s_.Commit();
  }
  ann_s_.SetInteractive(draw_, ButtonPressMask | ButtonReleaseMask | PointerMotionMask);
  if (ann_s_.window()) {
    static Cursor cross = 0;
    if (!cross) cross = XCreateFontCursor(x_.dpy, XC_crosshair);
    if (draw_) XDefineCursor(x_.dpy, ann_s_.window(), cross);
    else XUndefineCursor(x_.dpy, ann_s_.window());
  }
}

}  // namespace pcs::lx
