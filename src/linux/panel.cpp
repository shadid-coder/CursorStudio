#include "panel.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "../core/hotkey.hpp"
#include "../core/privacy.hpp"
#include "draw.hpp"
#include "lxapp.hpp"

#include <X11/Xatom.h>
#include <X11/Xutil.h>

namespace pcs::lx {

namespace {
const uint32_t kBg = 0x14161C, kCard = 0x1D2028, kInk = 0xE8EAF0, kDim = 0x8B91A1, kAccent = 0x2DD4BF, kDanger = 0xE5484D, kLine = 0x2A2E39;
const uint32_t kSwatches[] = {0x00E5FF, 0xFFD60A, 0xFF453A, 0x30D158, 0xBF5AF2, 0xFF9F0A, 0xFFFFFF, 0x0A84FF};
const char* kStyleNames[] = {"Ring", "Disc", "Crosshair", "Dashed", "Laser"};

void Font(cairo_t* cr, double px, bool bold) {
  cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, bold ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
  cairo_set_font_size(cr, px);
}
void Text(cairo_t* cr, double x, double y, const std::string& t, uint32_t col, double a = 1.0) {
  SetRgba(cr, col, a);
  cairo_move_to(cr, x, y);
  cairo_show_text(cr, t.c_str());
}
double TW(cairo_t* cr, const std::string& t) {
  cairo_text_extents_t e;
  cairo_text_extents(cr, t.c_str(), &e);
  return e.x_advance;
}
void RRect(cairo_t* cr, double x, double y, double w, double h, double r) {
  const double pi = 3.14159265358979;
  r = (std::min)(r, (std::min)(w, h) / 2);
  cairo_new_sub_path(cr);
  cairo_arc(cr, x + w - r, y + r, r, -pi / 2, 0);
  cairo_arc(cr, x + w - r, y + h - r, r, 0, pi / 2);
  cairo_arc(cr, x + r, y + h - r, r, pi / 2, pi);
  cairo_arc(cr, x + r, y + r, r, pi, 3 * pi / 2);
  cairo_close_path(cr);
}
}  // namespace

// Tiny immediate-mode widget layer.
struct Panel::Ui {
  cairo_t* cr;
  Panel& p;
  int id = 0;
  bool changed = false;
  bool Hit(double x, double y, double w, double h) const { return p.mx_ >= x && p.mx_ < x + w && p.my_ >= y && p.my_ < y + h; }

  bool Button(double x, double y, double w, double h, const std::string& label, uint32_t col, bool filled = false) {
    const bool hot = Hit(x, y, w, h);
    RRect(cr, x, y, w, h, 8);
    if (filled) SetRgba(cr, col, hot ? 1.0 : 0.85); else SetRgba(cr, hot ? 0x2B2F3B : kCard, 1.0);
    cairo_fill_preserve(cr);
    SetRgba(cr, col, filled ? 0.0 : 0.6);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);
    Font(cr, 14, true);
    Text(cr, x + (w - TW(cr, label)) / 2, y + h / 2 + 5, label, filled ? 0x0B0D11 : kInk);
    const bool fire = hot && p.clicked_;
    if (fire) p.clicked_ = false;
    return fire;
  }

  bool Toggle(double x, double y, double w, const std::string& label, bool& v) {
    const bool hot = Hit(x, y - 4, w, 28);
    Font(cr, 14, false);
    Text(cr, x, y + 14, label, kInk);
    const double tx = x + w - 44;
    RRect(cr, tx, y, 40, 20, 10);
    SetRgba(cr, v ? kAccent : 0x3A3F4E, 1.0);
    cairo_fill(cr);
    cairo_new_path(cr);
    cairo_arc(cr, v ? tx + 30 : tx + 10, y + 10, 7.5, 0, 6.2832);
    SetRgba(cr, 0xFFFFFF, 1.0);
    cairo_fill(cr);
    if (hot && p.clicked_) { v = !v; p.clicked_ = false; changed = true; return true; }
    return false;
  }

  bool Slider(double x, double y, double w, const std::string& label, double& v, double lo, double hi, const char* fmt) {
    const int myId = id++;
    char val[32];
    std::snprintf(val, sizeof val, fmt, v);
    Font(cr, 13, false);
    Text(cr, x, y + 12, label, kDim);
    Text(cr, x + w - TW(cr, val), y + 12, val, kInk);
    const double ty = y + 24, tw = w;
    const bool hot = Hit(x - 6, ty - 8, tw + 12, 24);
    if (hot && p.clicked_) { p.active_ = myId; p.clicked_ = false; }
    bool ch = false;
    if (p.active_ == myId && p.down_) {
      const double nv = lo + (hi - lo) * Clamp01((p.mx_ - x) / tw);
      if (std::fabs(nv - v) > 1e-9) { v = nv; ch = true; changed = true; }
    }
    cairo_set_line_width(cr, 4);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    SetRgba(cr, 0x3A3F4E, 1.0);
    cairo_move_to(cr, x, ty); cairo_line_to(cr, x + tw, ty); cairo_stroke(cr);
    const double f = Clamp01((v - lo) / (hi - lo));
    SetRgba(cr, kAccent, 1.0);
    cairo_move_to(cr, x, ty); cairo_line_to(cr, x + tw * f, ty); cairo_stroke(cr);
    cairo_new_path(cr);
    cairo_arc(cr, x + tw * f, ty, 7, 0, 6.2832);
    SetRgba(cr, 0xFFFFFF, 1.0);
    cairo_fill(cr);
    return ch;
  }

  // Row of selectable chips; returns the clicked index or -1.
  int Chips(double x, double y, double maxW, const std::vector<std::string>& names, int selected, double chipH = 28) {
    int hit = -1;
    double cx = x, cy = y;
    Font(cr, 13, false);
    for (size_t i = 0; i < names.size(); ++i) {
      const double w = TW(cr, names[i]) + 22;
      if (cx + w > x + maxW) { cx = x; cy += chipH + 6; }
      const bool hot = Hit(cx, cy, w, chipH), sel = static_cast<int>(i) == selected;
      RRect(cr, cx, cy, w, chipH, chipH / 2);
      SetRgba(cr, sel ? kAccent : (hot ? 0x2B2F3B : 0x242833), 1.0);
      cairo_fill(cr);
      Text(cr, cx + 11, cy + chipH / 2 + 5, names[i], sel ? 0x0B0D11 : kInk);
      if (hot && p.clicked_) { hit = static_cast<int>(i); p.clicked_ = false; }
      cx += w + 6;
    }
    return hit;
  }
};

Panel::~Panel() {
  if (surf_) cairo_surface_destroy(surf_);
  if (win_) XDestroyWindow(x_.dpy, win_);
}

bool Panel::Create() {
  win_ = XCreateSimpleWindow(x_.dpy, x_.root, 100, 80, static_cast<unsigned>(w_), static_cast<unsigned>(h_), 0, 0, kBg);
  if (!win_) return false;
  XStoreName(x_.dpy, win_, "Private Cursor Studio");
  Atom nameA = XInternAtom(x_.dpy, "_NET_WM_NAME", False), utf8 = XInternAtom(x_.dpy, "UTF8_STRING", False);
  const char* title = "Private Cursor Studio";
  XChangeProperty(x_.dpy, win_, nameA, utf8, 8, PropModeReplace, reinterpret_cast<const unsigned char*>(title), static_cast<int>(std::strlen(title)));
  XClassHint ch;
  char nm[] = "private-cursor-studio", cl[] = "PrivateCursorStudio";
  ch.res_name = nm;
  ch.res_class = cl;
  XSetClassHint(x_.dpy, win_, &ch);
  XSizeHints sh;
  std::memset(&sh, 0, sizeof sh);
  sh.flags = PMinSize | PMaxSize;
  sh.min_width = sh.max_width = w_;
  sh.min_height = sh.max_height = h_;
  XSetWMNormalHints(x_.dpy, win_, &sh);
  wmDelete_ = XInternAtom(x_.dpy, "WM_DELETE_WINDOW", False);
  XSetWMProtocols(x_.dpy, win_, &wmDelete_, 1);
  XSelectInput(x_.dpy, win_, ExposureMask | ButtonPressMask | ButtonReleaseMask | PointerMotionMask | StructureNotifyMask);
  surf_ = cairo_xlib_surface_create(x_.dpy, win_, DefaultVisual(x_.dpy, x_.scr), w_, h_);
  return surf_ != nullptr;
}

void Panel::Show() {
  if (!win_) return;
  XMapRaised(x_.dpy, win_);
  visible_ = true;
  Redraw();
}

void Panel::Hide() {
  if (win_ && visible_) XUnmapWindow(x_.dpy, win_);
  visible_ = false;
}

void Panel::Handle(const XEvent& ev) {
  switch (ev.type) {
    case ClientMessage:
      if (static_cast<Atom>(ev.xclient.data.l[0]) == wmDelete_) Hide();  // effects keep running; use Exit / Ctrl+Alt+Q to quit
      break;
    case Expose: if (ev.xexpose.count == 0) Redraw(); break;
    case MotionNotify: mx_ = ev.xmotion.x; my_ = ev.xmotion.y; if (down_) Redraw(); break;
    case ButtonPress:
      if (ev.xbutton.button == Button1) { mx_ = ev.xbutton.x; my_ = ev.xbutton.y; down_ = true; clicked_ = true; Redraw(); }
      break;
    case ButtonRelease:
      if (ev.xbutton.button == Button1) { down_ = false; active_ = -1; clicked_ = false; Redraw(); }
      break;
    case UnmapNotify: visible_ = false; break;
    case MapNotify: visible_ = true; break;
    default: break;
  }
}

void Panel::Tick(double now) {
  if (visible_ && now - lastDraw_ > 0.5 && !down_) Redraw();
}

void Panel::Redraw() {
  if (!surf_ || !visible_) return;
  lastDraw_ = NowSec();
  cairo_t* cr = cairo_create(surf_);
  cairo_push_group(cr);
  Draw(cr);
  cairo_pop_group_to_source(cr);
  cairo_paint(cr);
  cairo_destroy(cr);
  cairo_surface_flush(surf_);
  XFlush(x_.dpy);
  clicked_ = false;
}

void Panel::Draw(cairo_t* cr) {
  Settings& s = app_.settings();
  Ui ui{cr, *this};
  SetRgba(cr, kBg, 1.0);
  cairo_paint(cr);

  // ---- header ----
  Font(cr, 24, true);
  Text(cr, 24, 42, "Private Cursor Studio", kInk);
  Font(cr, 13, false);
  std::string status = app_.panic() ? "EMERGENCY HIDE is ON - nothing is shown" :
                       !app_.effectsActive() ? "Overlays unavailable (see note below)" :
                       app_.drawing() ? "Drawing mode" : app_.presentation() ? "Presentation mode" : s.masterEnabled ? "Effects are ON" : "Effects are OFF";
  Text(cr, 26, 62, status + "   -   fully offline, no telemetry", app_.panic() ? kDanger : kDim);

  bool edited = false;
  if (ui.Button(w_ - 24 - 90, 20, 90, 36, "Exit", kDanger, true)) { app_.Quit(); return; }
  if (ui.Button(w_ - 24 - 90 - 12 - 150, 20, 150, 36, app_.panic() ? "Resume" : "Emergency hide", kDanger)) app_.TogglePanic();
  if (ui.Button(w_ - 24 - 90 - 12 - 150 - 12 - 160, 20, 160, 36, app_.presentation() ? "End presentation" : "Presentation mode", kAccent)) app_.TogglePresentation();

  double y = 84;
  if (!app_.argb() || !app_.effectsActive()) {
    RRect(cr, 24, y, w_ - 48, 44, 8);
    SetRgba(cr, 0x3A2A10, 1.0);
    cairo_fill(cr);
    Font(cr, 13, false);
    const bool noArgb = !app_.argb();
    Text(cr, 36, y + 19, noArgb ? "This X server has no transparent (ARGB) visual - overlays cannot be shown." : "No compositing manager detected - overlays are disabled so they do not appear as solid boxes.", 0xFFC857);
    Text(cr, 36, y + 36, noArgb ? "Use a desktop session with compositing (GNOME/KDE/Xfce on X11)." : "Enable desktop compositing, or start the app with --force to override.", 0xFFC857);
    y += 56;
  }

  // ---- left card: effects ----
  const double lx = 24, cw = 360, rx = lx + cw + 32;
  RRect(cr, lx, y, cw, 344, 12); SetRgba(cr, kCard, 1.0); cairo_fill(cr);
  Font(cr, 15, true); Text(cr, lx + 16, y + 28, "Effects", kInk);
  double ey = y + 44;
  edited |= ui.Toggle(lx + 16, ey, cw - 32, "All effects (master switch)", s.masterEnabled); ey += 32;
  edited |= ui.Toggle(lx + 16, ey, cw - 32, "Cursor highlight", s.hlEnabled); ey += 32;
  edited |= ui.Toggle(lx + 16, ey, cw - 32, "Lag compensation (prediction)", s.hlPredict); ey += 32;
  edited |= ui.Toggle(lx + 16, ey, cw - 32, "Click ripples", s.rpEnabled); ey += 32;
  edited |= ui.Toggle(lx + 16, ey, cw - 32, "Motion trail", s.trEnabled); ey += 32;
  edited |= ui.Toggle(lx + 16, ey, cw - 32, "Spotlight", s.spEnabled); ey += 32;
  edited |= ui.Toggle(lx + 16, ey, cw - 32, "Click counter", s.ctEnabled); ey += 32;
  edited |= ui.Toggle(lx + 16, ey, cw - 32, "Keystroke display (shortcuts only)", s.kvEnabled); ey += 32;
  if (!app_.paths().portable) edited |= ui.Toggle(lx + 16, ey, cw - 32, "Start with my desktop session", s.startWithWindows);

  // ---- right card: look ----
  RRect(cr, rx, y, cw, 344, 12); SetRgba(cr, kCard, 1.0); cairo_fill(cr);
  Font(cr, 15, true); Text(cr, rx + 16, y + 28, "Look", kInk);
  double sy = y + 42;
  edited |= ui.Slider(rx + 16, sy, cw - 32, "Overall opacity", s.opacity, 0.2, 1.0, "%.2f"); sy += 44;
  edited |= ui.Slider(rx + 16, sy, cw - 32, "Highlight size", s.hlRadius, 14, 120, "%.0f px"); sy += 44;
  edited |= ui.Slider(rx + 16, sy, cw - 32, "Highlight thickness", s.hlThickness, 1, 12, "%.1f px"); sy += 44;
  edited |= ui.Slider(rx + 16, sy, cw - 32, "Spotlight radius", s.spRadius, 60, 500, "%.0f px"); sy += 44;
  edited |= ui.Slider(rx + 16, sy, cw - 32, "Spotlight dimming", s.spDim, 0.1, 0.95, "%.2f"); sy += 44;
  double fps = s.maxFps;
  if (ui.Slider(rx + 16, sy, cw - 32, "Max frame rate", fps, 20, 144, "%.0f fps")) { s.maxFps = static_cast<int>(std::lround(fps)); }
  y += 360;

  // ---- style / colour / presets ----
  RRect(cr, lx, y, w_ - 48, 150, 12); SetRgba(cr, kCard, 1.0); cairo_fill(cr);
  Font(cr, 13, true); Text(cr, lx + 16, y + 24, "Highlight style", kDim);
  int st = ui.Chips(lx + 150, y + 8, w_ - 48 - 170, {kStyleNames[0], kStyleNames[1], kStyleNames[2], kStyleNames[3], kStyleNames[4]}, s.hlStyle);
  if (st >= 0) { s.hlStyle = st; edited = true; }
  Font(cr, 13, true); Text(cr, lx + 16, y + 62, "Highlight colour", kDim);
  for (size_t i = 0; i < sizeof kSwatches / sizeof kSwatches[0]; ++i) {
    const double sx = lx + 150 + static_cast<double>(i) * 34, sy2 = y + 46;
    cairo_new_path(cr);
    cairo_arc(cr, sx + 13, sy2 + 13, 12, 0, 6.2832);
    SetRgba(cr, kSwatches[i], 1.0);
    cairo_fill_preserve(cr);
    SetRgba(cr, s.hlColor == kSwatches[i] ? 0xFFFFFF : kLine, 1.0);
    cairo_set_line_width(cr, s.hlColor == kSwatches[i] ? 3 : 1);
    cairo_stroke(cr);
    if (ui.Hit(sx, sy2, 26, 26) && clicked_) { s.hlColor = kSwatches[i]; clicked_ = false; edited = true; }
  }
  Font(cr, 13, true); Text(cr, lx + 16, y + 100, "Presets", kDim);
  auto names = app_.AllPresetNames();
  int sel = -1;
  for (size_t i = 0; i < names.size(); ++i) if (names[i] == s.activePreset) sel = static_cast<int>(i);
  int pk = ui.Chips(lx + 150, y + 84, w_ - 48 - 170, names, sel);
  if (pk >= 0) { app_.ApplyPreset(names[static_cast<size_t>(pk)]); edited = false; }
  y += 166;

  // ---- actions ----
  if (ui.Button(lx, y, 170, 38, app_.drawing() ? "Stop drawing" : "Drawing mode", kAccent)) app_.ToggleDraw();
  if (ui.Button(lx + 182, y, 170, 38, "Reset click counter", kAccent)) app_.ResetCounter();
  char info[160];
  std::snprintf(info, sizeof info, "Clicks %d   |   %d monitor(s)   |   %.0f fps", app_.counter().total(), app_.monitorCount(), app_.fps());
  Font(cr, 13, false);
  Text(cr, w_ - 24 - TW(cr, info), y + 24, info, kDim);
  y += 54;
  Font(cr, 12, false);
  auto sc = [&](const char* id) -> std::string {
    for (const auto& d : HotkeyDefs()) if (std::string(d.id) == id) return s.hotkeys.*(d.member);
    return "";
  };
  Text(cr, lx, y + 4, "Shortcuts:  effects " + sc("toggleEffects") + "   spotlight " + sc("toggleSpotlight") + "   draw " + sc("toggleDraw") +
                        "   presentation " + sc("togglePresentation") + "   panel " + sc("showDashboard"), kDim);
  Text(cr, lx, y + 22, "Emergency hide " + sc("emergencyHide") + "   |   QUIT " + sc("quitApp") + "   |   or run:  private-cursor-studio --quit", kDim);

  if (edited) app_.OnSettingsEdited();
}

}  // namespace pcs::lx
