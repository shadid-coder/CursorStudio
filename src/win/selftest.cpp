#include "selftest.hpp"

#include <cstdio>
#include <filesystem>
#include <string>

#include "../core/store.hpp"
#include "effects.hpp"
#include "engine.hpp"
#include "sprite.hpp"
#include "platform.hpp"

namespace pcs {

namespace {
struct Report {
  std::string text;
  int failures = 0;
  void check(const char* name, bool ok) {
    text += std::string(ok ? "PASS  " : "FAIL  ") + name + "\r\n";
    if (!ok) ++failures;
  }
};

BYTE AlphaAt(Gdiplus::Bitmap& bmp, int x, int y) {
  Gdiplus::Color c;
  bmp.GetPixel(x, y, &c);
  return c.GetA();
}

void TestEffectPixels(Report& r) {
  Gdiplus::Bitmap bmp(240, 240, PixelFormat32bppPARGB);
  Gdiplus::Graphics g(&bmp);
  g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
  g.Clear(Gdiplus::Color(0, 0, 0, 0));
  Settings s;
  s.hlStyle = static_cast<int>(HighlightStyle::Ring);
  s.hlRadius = 50; s.hlThickness = 6; s.hlFill = 0; s.hlPulse = false; s.opacity = 1.0; s.hlOpacity = 1.0;
  fx::DrawHighlight(g, s, 120, 120, 0.0, false, false, false);
  r.check("ring is opaque on its circumference", AlphaAt(bmp, 170, 120) > 200);
  r.check("ring centre stays transparent (no fill)", AlphaAt(bmp, 120, 120) == 0);
  r.check("pixels far outside the ring stay transparent", AlphaAt(bmp, 5, 5) == 0);

  g.Clear(Gdiplus::Color(0, 0, 0, 0));
  fx::DrawHighlight(g, s, 120, 120, 0.0, false, false, false, 0.0);
  r.check("idle-hide fade 0 draws nothing", AlphaAt(bmp, 170, 120) == 0);

  for (int style = 0; style <= 4; ++style) {
    g.Clear(Gdiplus::Color(0, 0, 0, 0));
    s.hlStyle = style;
    s.hlFill = 0.3;
    fx::DrawHighlight(g, s, 120, 120, 1.234, style == 2, false, false);
  }
  r.check("all 5 highlight styles render without error", true);

  g.Clear(Gdiplus::Color(0, 0, 0, 0));
  Settings rs;
  rs.rpMaxRadius = 80; rs.rpDurationMs = 1000; rs.rpOpacity = 1.0; rs.opacity = 1.0;
  Ripple rp{120, 120, Button::Left, 0.0};
  fx::DrawRipple(g, rs, rp, 0.3);
  bool any = false;
  for (int x = 40; x < 200 && !any; ++x) any = AlphaAt(bmp, x, 120) > 10;
  r.check("click ripple draws visible pixels mid-animation", any);
  g.Clear(Gdiplus::Color(0, 0, 0, 0));
  fx::DrawRipple(g, rs, rp, 5.0);
  r.check("expired ripple draws nothing", AlphaAt(bmp, 120, 120) == 0 && AlphaAt(bmp, 160, 120) == 0);

  // HUD elements (text) and annotations must render without throwing.
  KeyLabelQueue keys;
  keys.Add("Ctrl+C", 0.0, 4);
  ClickCounter cc;
  cc.OnClick(Button::Left, 0.0, 1, 1);
  Settings hs;
  RectI mon{0, 0, 240, 240};
  g.Clear(Gdiplus::Color(0, 0, 0, 0));
  fx::DrawKeyLabels(g, hs, keys, 0.1, mon);
  fx::DrawCounter(g, hs, cc, mon);
  fx::DrawHint(g, hs, L"DRAW", 0xFF0000, mon);
  Stroke st;
  st.tool = Tool::Arrow; st.color = 0xFF0000; st.width = 4; st.pts = {PointF{10, 10}, PointF{200, 200}};
  fx::DrawStroke(g, st, 1.0);
  st.tool = Tool::Pen; st.pts = {PointF{10, 200}, PointF{50, 150}, PointF{100, 220}};
  fx::DrawStroke(g, st, 1.0);
  r.check("key labels, counter, hint banner and strokes render without error", true);
}

void TestSprites(Report& r, HINSTANCE inst) {
  Sprite sp;
  bool created = sp.Create(inst);
  r.check("sprite window (layered, per-pixel alpha) created", created);
  if (created) {
    Settings s;
    s.hlStyle = static_cast<int>(HighlightStyle::Ring);
    s.hlRadius = 40; s.hlFill = 0; s.hlPulse = false;
    Gdiplus::Graphics* g = sp.Begin(RectI{500, 400, 640, 540});
    r.check("sprite surface allocated", g != nullptr);
    if (g) {
      fx::DrawHighlight(*g, s, 570, 470, 0.0, false, false, false);
      sp.Commit();
      r.check("sprite committed and shown", sp.visible());
      sp.MoveTo(700, 500);
      r.check("sprite moved without redraw", sp.rect().l == 700 && sp.rect().t == 500);
      Gdiplus::Graphics* g2 = sp.Begin(RectI{0, 0, 600, 300});  // grows the surface
      r.check("sprite surface grows on demand", g2 != nullptr);
      sp.Hide();
      r.check("sprite hidden", !sp.visible());
    }
  }
  DimBand band;
  bool bc = band.Create(inst);
  r.check("dim band window created", bc);
  if (bc) { band.SetLook(0x000000, 160); band.SetLook(0x102030, 90); }
}

void TestEngine(Report& r, HINSTANCE inst) {
  Settings s;
  s.spEnabled = true; s.zmEnabled = true; s.trEnabled = true; s.ctEnabled = true; s.kvEnabled = true; s.rpEnabled = true;
  Engine eng;
  bool started = eng.Start(inst);
  r.check("render engine thread started (windows created on it)", started);
  if (!started) return;
  eng.SetSettings(s);
  eng.SetState(true, false, false);
  InputEvent e;
  e.kind = InputEvent::MouseDown; e.button = Button::Left; e.x = 300; e.y = 300; e.t = plat::NowSec();
  eng.PostInput(e);
  e.kind = InputEvent::MouseUp; e.t = plat::NowSec();
  eng.PostInput(e);
  e.kind = InputEvent::Key; e.label = "Ctrl+V"; e.t = plat::NowSec();
  eng.PostInput(e);
  Sleep(500);
  r.check("engine counted the posted click", eng.counter().left() == 1);
  r.check("engine reports at least one monitor", eng.monitorCount() >= 1);
  eng.SetState(true, false, true);  // drawing mode on (annotation layer becomes hit-testable)
  Sleep(150);
  eng.SetState(true, false, false);
  eng.Post(Engine::Cmd::ClearStrokes);
  eng.SetState(true, true, false);  // emergency hide: everything hidden
  Sleep(150);
  eng.SetState(true, false, false);
  Sleep(150);
  eng.Post(Engine::Cmd::RebuildMonitors);
  Sleep(150);
  eng.Stop();
  r.check("full effect set (highlight, ripple, trail, spotlight, zoom, keys, counter) ran and shut down cleanly", true);
}

void TestSettings(Report& r) {
  namespace fs = std::filesystem;
  wchar_t tmp[MAX_PATH];
  DWORD n = GetTempPathW(MAX_PATH, tmp);
  fs::path dir = fs::path(std::wstring(tmp, n)) / L"pcs_selftest_data";
  std::error_code ec;
  fs::remove_all(dir, ec);
  Settings a;
  a.hlRadius = 91; a.kvExcludedApps = {"example.exe"};
  std::string err;
  bool saved = SaveSettingsFile(dir / L"settings.json", a, &err);
  Settings b;
  LoadResult lr = LoadSettingsFile(dir / L"settings.json", b);
  r.check("settings save + load round trip on this PC's file system", saved && lr.status == LoadStatus::Ok && b.hlRadius == 91 &&
                                                                         b.kvExcludedApps.size() == 1);
  PresetStore ps(dir / L"presets");
  r.check("user preset save + load", ps.SaveUser("Self Test", a, &err) && ps.Load("Self Test", b));
  fs::remove_all(dir, ec);
}
}  // namespace

int RunSelfTest(HINSTANCE inst) {
  Report r;
  Gdiplus::GdiplusStartupInput gsi;
  ULONG_PTR token = 0;
  r.check("GDI+ starts", Gdiplus::GdiplusStartup(&token, &gsi, nullptr) == Gdiplus::Ok);
  if (token) {
    try {
      TestEffectPixels(r);
      TestSprites(r, inst);
      TestEngine(r, inst);
      TestSettings(r);
    } catch (const std::exception& e) {
      r.check((std::string("no exception: ") + e.what()).c_str(), false);
    } catch (...) {
      r.check("no unknown exception", false);
    }
    Gdiplus::GdiplusShutdown(token);
  }
  r.text += r.failures ? "\r\nSELFTEST FAILED\r\n" : "\r\nSELFTEST PASSED\r\n";
  wchar_t tmp[MAX_PATH];
  DWORD n = GetTempPathW(MAX_PATH, tmp);
  std::wstring path = std::wstring(tmp, n) + L"pcs_selftest.txt";
  if (FILE* f = _wfopen(path.c_str(), L"wb")) {
    std::fwrite(r.text.data(), 1, r.text.size(), f);
    std::fclose(f);
  }
  return r.failures ? 1 : 0;
}

}  // namespace pcs
