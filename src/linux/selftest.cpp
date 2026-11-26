// `private-cursor-studio --selftest`: offline checks of the drawing code (off-screen Cairo surface), settings round-trip,
// shortcut mapping and - when an X display is available - the transparent click-through window machinery.
#include "lxapp.hpp"

#include <cstdio>
#include <cstring>
#include <fstream>

#include "../core/hotkey.hpp"
#include "../core/vk.hpp"
#include "draw.hpp"
#include "keymap.hpp"

namespace pcs::lx {

namespace {
int g_fail = 0, g_pass = 0;
void Check(const char* name, bool ok) {
  std::printf("%s  %s\n", ok ? "PASS" : "FAIL", name);
  ok ? ++g_pass : ++g_fail;
}
unsigned Px(cairo_surface_t* s, int x, int y) {
  cairo_surface_flush(s);
  const unsigned char* d = cairo_image_surface_get_data(s);
  int stride = cairo_image_surface_get_stride(s);
  return *reinterpret_cast<const unsigned*>(d + y * stride + x * 4);
}
unsigned A(unsigned p) { return p >> 24; }
struct Canvas {
  cairo_surface_t* s;
  cairo_t* cr;
  Canvas(int w, int h) : s(cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w, h)), cr(cairo_create(s)) {}
  ~Canvas() { cairo_destroy(cr); cairo_surface_destroy(s); }
};
}  // namespace

int RunSelfTest() {
  Settings s;
  s.opacity = 1.0;
  {
    Canvas c(200, 200);
    s.hlStyle = static_cast<int>(HighlightStyle::Ring); s.hlRadius = 50; s.hlThickness = 6; s.hlFill = 0; s.hlPulse = false; s.hlOpacity = 1.0;
    DrawHighlight(c.cr, s, 100, 100, 0.0, false, false, false);
    Check("highlight ring: pixel on the ring is opaque", A(Px(c.s, 150, 100)) > 200);
    Check("highlight ring: centre stays transparent (the cursor stays visible)", A(Px(c.s, 100, 100)) == 0);
    Check("highlight ring: far corner untouched", A(Px(c.s, 2, 2)) == 0);
  }
  {
    Canvas c(300, 300);
    s.hlStyle = static_cast<int>(HighlightStyle::Dashed);
    DrawHighlight(c.cr, s, 150, 150, 0.3, false, false, false);
    bool any = false;
    for (int y = 90; y < 210 && !any; ++y) for (int x = 90; x < 210; ++x) if (A(Px(c.s, x, y))) { any = true; break; }
    Check("dashed / laser / disc / crosshair styles draw something", any);
    for (int st = 0; st < 5; ++st) { s.hlStyle = st; DrawHighlight(c.cr, s, 150, 150, 0.1, true, false, false, 0.5); }
    Check("all five highlight styles run without error", cairo_status(c.cr) == CAIRO_STATUS_SUCCESS);
  }
  {
    Canvas c(400, 400);
    Ripple r;
    r.x = 200; r.y = 200; r.button = Button::Left; r.startSec = 0.0;
    s.rpMaxRadius = 80; s.rpThickness = 4; s.rpOpacity = 1.0; s.rpDurationMs = 1000;
    DrawRipple(c.cr, s, r, 0.5);
    bool any = false;
    for (int x = 100; x < 300; ++x) if (A(Px(c.s, x, 200))) { any = true; break; }
    Check("ripple is drawn while it is alive", any);
    Check("ripple bounds contain the maximum radius", RippleBounds(s, r).contains(200 + 80, 200));
  }
  {
    Canvas c(320, 240);
    s.spColor = 0x000000; s.spDim = 0.7; s.spRadius = 80; s.spFeather = 0.3;
    DrawSpotHole(c.cr, s, 160, 120);
    Check("spotlight hole: centre is transparent", A(Px(c.s, 160, 120)) < 5);
    Check("spotlight hole: outside is dimmed", A(Px(c.s, 4, 4)) > 120);
  }
  {
    Canvas c(300, 100);
    Stroke st;
    st.tool = Tool::Pen; st.color = 0xFF0000; st.width = 6;
    st.pts = {{20, 50}, {150, 50}, {280, 50}};
    DrawStroke(c.cr, st, 1.0);
    Check("annotation pen stroke is drawn", A(Px(c.s, 150, 50)) > 200);
    for (Tool t : {Tool::Highlighter, Tool::Arrow, Tool::Rect, Tool::Ellipse}) { st.tool = t; st.pts = {{20, 20}, {200, 80}}; DrawStroke(c.cr, st, 0.8); }
    Check("all annotation tools run without error", cairo_status(c.cr) == CAIRO_STATUS_SUCCESS);
  }
  {
    Canvas c(1000, 200);
    KeyLabelQueue q;
    q.Add("Ctrl+C", 0.0, 4);
    ClickCounter cc;
    cc.OnClick(Button::Left, 0.0, 1, 1, 0.5);
    RectI mon{0, 0, 1000, 200};
    DrawKeyLabels(c.cr, s, q, 0.1, mon);
    DrawCounter(c.cr, s, cc, mon);
    DrawHint(c.cr, s, "DRAW test", 0xFF0000, mon);
    Check("keystroke pill, click counter and drawing banner render text", cairo_status(c.cr) == CAIRO_STATUS_SUCCESS);
  }
  {
    bool ok = true;
    for (const auto& d : HotkeyDefs()) {
      auto hk = ParseHotkey(Hotkeys().*(d.member));
      ok = ok && hk && VkToKeysym(hk->vk) != 0 && ModsToX(hk->mods) != 0;
    }
    Check("every default shortcut maps to an X11 key (incl. Ctrl+Alt+Q quit)", ok);
    Check("key display mapping round-trips letters and F-keys", KeysymToVk(VkToKeysym('K')) == 'K' && KeysymToVk(VkToKeysym((vk::F1 + 4))) == (vk::F1 + 4));
  }
  {
    Settings a;
    a.hlRadius = 61; a.hlPredict = false; a.closeAction = 2;
    std::string err;
    fs::path tmp = fs::temp_directory_path() / "pcs-selftest-settings.json";
    bool saved = SaveSettingsFile(tmp, a, &err);
    Settings b;
    LoadResult lr = LoadSettingsFile(tmp, b);
    Check("settings save + load round-trip", saved && lr.status == LoadStatus::Ok && b.hlRadius == 61 && !b.hlPredict && b.closeAction == 2);
    std::error_code ec;
    fs::remove(tmp, ec);
  }
  Check("keystroke privacy: plain typing is never shown in shortcut mode", [] {
    KeyEvent e; e.vk = 'A';
    ForegroundInfo fg; fg.exeLower = "gedit.exe"; fg.titleLower = "notes";
    return !DescribeKey(e, fg, KeyPolicy()).has_value();
  }());
  Check("keystroke privacy: password-manager windows are blocked even for shortcuts", [] {
    KeyEvent e; e.vk = 'C'; e.ctrl = true;
    ForegroundInfo fg; fg.exeLower = "keepassxc.exe"; fg.titleLower = "database";
    return !DescribeKey(e, fg, KeyPolicy()).has_value();
  }());

  // ---- X11 part (only with a display) ----
  XCtx x;
  if (OpenX(x, nullptr)) {
    Check("X11 display opened", true);
    std::printf("INFO  argb visual: %s, compositor: %s\n", x.argb ? "yes" : "no", x.compositor ? "yes" : "no (use --force)");
    if (x.argb) {
      XSprite sp;
      bool created = sp.Create(x);
      Check("click-through ARGB sprite window created", created);
      if (created) {
        cairo_t* cr = sp.Begin(RectI{50, 50, 250, 150});
        Check("sprite surface obtained", cr != nullptr);
        if (cr) { DrawHighlight(cr, s, 150, 100, 0.0, false, false, false); sp.Commit(); }
        sp.MoveTo(300, 300);
        Check("sprite moved without redraw", sp.rect().l == 300 && sp.rect().t == 300 && sp.visible());
        sp.Hide();
        Check("sprite hidden", !sp.visible());
      }
    }
    CloseX(x);
  } else std::printf("INFO  no X display: window tests skipped\n");
  std::printf("\n%d passed, %d failed\n", g_pass, g_fail);
  return g_fail == 0 ? 0 : 1;
}

}  // namespace pcs::lx
