#include "effects.hpp"

#include <cmath>

#include "platform.hpp"

using namespace Gdiplus;

namespace pcs::fx {

static const double kPi = 3.14159265358979;

Color Col(uint32_t rgb, double alpha) {
  Rgb c = Unpack(rgb);
  return Color(static_cast<BYTE>(std::lround(Clamp01(alpha) * 255.0)), c.r, c.g, c.b);
}

const FontFamily* Family() {
  static FontFamily* f = [] {
    FontFamily* ff = new FontFamily(L"Segoe UI");  // intentionally never freed (outlives GdiplusShutdown safely)
    if (!ff->IsAvailable()) { delete ff; ff = FontFamily::GenericSansSerif()->Clone(); }
    return ff;
  }();
  return f;
}

void RoundRectPath(GraphicsPath& p, float x, float y, float w, float h, float r) {
  float d = (std::min)(r * 2.0f, (std::min)(w, h));
  p.AddArc(x, y, d, d, 180, 90);
  p.AddArc(x + w - d, y, d, d, 270, 90);
  p.AddArc(x + w - d, y + h - d, d, d, 0, 90);
  p.AddArc(x, y + h - d, d, d, 90, 90);
  p.CloseFigure();
}

double RippleDurationSec(const Settings& s) { return s.rpDurationMs / 1000.0 / s.speed; }
double TrailLifeSec(const Settings& s) { return s.trLifetimeMs / 1000.0 / s.speed; }

// ---------------- highlight ----------------
RectI HighlightBounds(const Settings& s, double cx, double cy) {
  return CircleBounds(cx, cy, s.hlRadius * 1.1 + s.hlThickness + 26);
}

void DrawHighlight(Graphics& g, const Settings& s, double cx, double cy, double now, bool l, bool r, bool m, double fade) {
  const double A = s.opacity * s.hlOpacity * fade;
  double R = s.hlRadius, thick = s.hlThickness, fill = s.hlFill;
  uint32_t col = s.hlColor;
  bool pressed = false;
  if (s.rpHoldRing) {
    if (l) { col = s.rpLeftColor; pressed = true; }
    else if (r) { col = s.rpRightColor; pressed = true; }
    else if (m) { col = s.rpMidColor; pressed = true; }
  }
  if (pressed) { R *= 0.88; fill = (std::max)(fill, 0.35); }
  else if (s.hlPulse) R *= 1.0 + 0.07 * std::sin(2.0 * kPi * now * s.hlPulseSpeed * s.speed);

  const float x = static_cast<float>(cx - R), y = static_cast<float>(cy - R), d = static_cast<float>(2 * R);
  Pen glow(Col(col, 0.18 * A), static_cast<REAL>(thick + 10));
  Pen ring(Col(col, A), static_cast<REAL>(thick));
  glow.SetLineJoin(LineJoinRound);
  ring.SetLineJoin(LineJoinRound);

  switch (static_cast<HighlightStyle>(s.hlStyle)) {
    case HighlightStyle::Ring:
    case HighlightStyle::Crosshair: {
      if (fill > 0.001) { SolidBrush b(Col(col, fill * s.opacity * fade)); g.FillEllipse(&b, x, y, d, d); }
      g.DrawEllipse(&glow, x, y, d, d);
      g.DrawEllipse(&ring, x, y, d, d);
      if (static_cast<HighlightStyle>(s.hlStyle) == HighlightStyle::Crosshair) {
        Pen cross(Col(col, A), static_cast<REAL>((std::max)(1.0, thick * 0.6)));
        cross.SetStartCap(LineCapRound);
        cross.SetEndCap(LineCapRound);
        float rr = static_cast<float>(R), gap = rr * 0.45f, ext = 16.0f;
        g.DrawLine(&cross, static_cast<float>(cx) - rr - ext, static_cast<float>(cy), static_cast<float>(cx) - gap, static_cast<float>(cy));
        g.DrawLine(&cross, static_cast<float>(cx) + gap, static_cast<float>(cy), static_cast<float>(cx) + rr + ext, static_cast<float>(cy));
        g.DrawLine(&cross, static_cast<float>(cx), static_cast<float>(cy) - rr - ext, static_cast<float>(cx), static_cast<float>(cy) - gap);
        g.DrawLine(&cross, static_cast<float>(cx), static_cast<float>(cy) + gap, static_cast<float>(cx), static_cast<float>(cy) + rr + ext);
      }
      break;
    }
    case HighlightStyle::Disc: {
      SolidBrush b(Col(col, (std::max)(0.2, fill + 0.25) * A * 0.9));
      g.FillEllipse(&b, x, y, d, d);
      Pen edge(Col(col, A), static_cast<REAL>((std::max)(1.0, thick * 0.5)));
      g.DrawEllipse(&edge, x, y, d, d);
      break;
    }
    case HighlightStyle::Dashed: {
      if (fill > 0.001) { SolidBrush b(Col(col, fill * s.opacity * fade)); g.FillEllipse(&b, x, y, d, d); }
      ring.SetStartCap(LineCapRound);
      ring.SetEndCap(LineCapRound);
      double a0 = std::fmod(now * 90.0 * s.speed * s.hlPulseSpeed, 360.0);
      for (int i = 0; i < 8; ++i) g.DrawArc(&ring, x, y, d, d, static_cast<REAL>(a0 + i * 45.0), 28.0f);
      break;
    }
    case HighlightStyle::Laser: {
      double core = (std::max)(5.0, R * 0.2);
      for (int i = 4; i >= 1; --i) {
        double rr = core * (1.0 + i * 0.9);
        SolidBrush b(Col(col, 0.07 * (5 - i) * A));
        g.FillEllipse(&b, static_cast<REAL>(cx - rr), static_cast<REAL>(cy - rr), static_cast<REAL>(2 * rr), static_cast<REAL>(2 * rr));
      }
      SolidBrush c(Col(col, A));
      g.FillEllipse(&c, static_cast<REAL>(cx - core), static_cast<REAL>(cy - core), static_cast<REAL>(2 * core), static_cast<REAL>(2 * core));
      SolidBrush w(Color(static_cast<BYTE>(200 * s.opacity * fade), 255, 255, 255));
      g.FillEllipse(&w, static_cast<REAL>(cx - core * 0.4), static_cast<REAL>(cy - core * 0.4), static_cast<REAL>(core * 0.8), static_cast<REAL>(core * 0.8));
      break;
    }
  }
}

// ---------------- ripple ----------------
RectI RippleBounds(const Settings& s, const Ripple& rp) {
  return CircleBounds(rp.x, rp.y, s.rpMaxRadius + s.rpThickness + 6);
}

void DrawRipple(Graphics& g, const Settings& s, const Ripple& rp, double now) {
  double p = RippleSet::Progress(rp, now, RippleDurationSec(s));
  if (p >= 1.0) return;
  uint32_t col = rp.button == Button::Left ? s.rpLeftColor : rp.button == Button::Right ? s.rpRightColor : s.rpMidColor;
  double radius = Lerp(6.0, s.rpMaxRadius, EaseOutCubic(p));
  double a = s.opacity * s.rpOpacity * std::pow(1.0 - p, 1.4);
  float x = static_cast<float>(rp.x - radius), y = static_cast<float>(rp.y - radius), d = static_cast<float>(2 * radius);
  SolidBrush fillB(Col(col, a * 0.22));
  g.FillEllipse(&fillB, x, y, d, d);
  Pen pen(Col(col, a), static_cast<REAL>(s.rpThickness * (1.0 - 0.6 * p) + 0.5));
  g.DrawEllipse(&pen, x, y, d, d);
}

// ---------------- trail ----------------
RectI TrailBounds(const Settings& s, const Trail& t) {
  RectI out;
  int pad = static_cast<int>(std::ceil(s.trWidth)) + 4;
  for (const auto& p : t.points()) out = Union(out, CircleBounds(p.x, p.y, pad));
  return out;
}

void DrawTrail(Graphics& g, const Settings& s, const Trail& t, double now) {
  const auto& pts = t.points();
  if (pts.size() < 2) return;
  const double life = TrailLifeSec(s);
  Pen pen(Color(255, 255, 255, 255), 1.0f);
  pen.SetStartCap(LineCapRound);
  pen.SetEndCap(LineCapRound);
  pen.SetLineJoin(LineJoinRound);
  for (size_t i = 1; i < pts.size(); ++i) {
    double age = Clamp01((now - pts[i].t) / life);
    double a = (1.0 - age) * s.trOpacity * s.opacity;
    if (a <= 0.01) continue;
    uint32_t col = s.trColor;
    if (s.trStyle == static_cast<int>(TrailStyle::Rainbow)) {
      Rgb c = HsvToRgb(std::fmod(pts[i].t * 160.0, 360.0), 0.85, 1.0);
      col = (static_cast<uint32_t>(c.r) << 16) | (static_cast<uint32_t>(c.g) << 8) | c.b;
    }
    pen.SetColor(Col(col, a));
    pen.SetWidth(static_cast<REAL>((std::max)(1.0, s.trWidth * (1.0 - age * 0.85))));
    g.DrawLine(&pen, static_cast<REAL>(pts[i - 1].x), static_cast<REAL>(pts[i - 1].y), static_cast<REAL>(pts[i].x),
               static_cast<REAL>(pts[i].y));
  }
}

// ---------------- annotations ----------------
void DrawStroke(Graphics& g, const Stroke& st, double alpha) {
  if (st.pts.empty() || alpha <= 0.0) return;
  const bool marker = st.tool == Tool::Highlighter;
  Pen pen(Col(st.color, marker ? 0.38 * alpha : alpha), static_cast<REAL>(st.width));
  pen.SetLineJoin(LineJoinRound);
  pen.SetStartCap(marker ? LineCapSquare : LineCapRound);
  pen.SetEndCap(marker ? LineCapSquare : LineCapRound);
  switch (st.tool) {
    case Tool::Pen:
    case Tool::Highlighter: {
      if (st.pts.size() == 1) {
        SolidBrush b(Col(st.color, alpha));
        float r = static_cast<float>(st.width / 2);
        g.FillEllipse(&b, static_cast<float>(st.pts[0].x) - r, static_cast<float>(st.pts[0].y) - r, 2 * r, 2 * r);
        return;
      }
      std::vector<Gdiplus::PointF> v;
      v.reserve(st.pts.size());
      for (auto& p : st.pts) v.push_back(Gdiplus::PointF(static_cast<REAL>(p.x), static_cast<REAL>(p.y)));
      g.DrawLines(&pen, v.data(), static_cast<INT>(v.size()));
      break;
    }
    case Tool::Arrow: {
      if (st.pts.size() < 2) return;
      auto head = ArrowHead(st.pts[0], st.pts[1], st.width);
      g.DrawLine(&pen, static_cast<REAL>(st.pts[0].x), static_cast<REAL>(st.pts[0].y),
                 static_cast<REAL>((head[1].x + head[2].x) / 2), static_cast<REAL>((head[1].y + head[2].y) / 2));
      Gdiplus::PointF tri[3] = {Gdiplus::PointF(static_cast<REAL>(head[0].x), static_cast<REAL>(head[0].y)),
                       Gdiplus::PointF(static_cast<REAL>(head[1].x), static_cast<REAL>(head[1].y)),
                       Gdiplus::PointF(static_cast<REAL>(head[2].x), static_cast<REAL>(head[2].y))};
      SolidBrush b(Col(st.color, alpha));
      g.FillPolygon(&b, tri, 3);
      break;
    }
    case Tool::Rect:
    case Tool::Ellipse: {
      if (st.pts.size() < 2) return;
      float x0 = static_cast<float>((std::min)(st.pts[0].x, st.pts[1].x)), y0 = static_cast<float>((std::min)(st.pts[0].y, st.pts[1].y));
      float w = static_cast<float>(std::fabs(st.pts[1].x - st.pts[0].x)), h = static_cast<float>(std::fabs(st.pts[1].y - st.pts[0].y));
      if (st.tool == Tool::Rect) g.DrawRectangle(&pen, x0, y0, w, h);
      else g.DrawEllipse(&pen, x0, y0, w, h);
      break;
    }
  }
}

// ---------------- HUD ----------------
static void PlaceBox(const RectI& mon, ScreenPos pos, float w, float h, float& x, float& y) {
  const float mx = 48.0f, top = 40.0f, bottom = 96.0f;
  switch (pos) {
    case ScreenPos::BottomCenter: x = mon.l + (mon.w() - w) / 2; y = mon.b - bottom - h; break;
    case ScreenPos::BottomLeft: x = mon.l + mx; y = mon.b - bottom - h; break;
    case ScreenPos::BottomRight: x = mon.r - mx - w; y = mon.b - bottom - h; break;
    case ScreenPos::TopCenter: x = mon.l + (mon.w() - w) / 2; y = mon.t + top; break;
    case ScreenPos::TopLeft: x = mon.l + mx; y = mon.t + top; break;
    default: x = mon.r - mx - w; y = mon.t + top; break;
  }
}

static void Pill(Graphics& g, float x, float y, float w, float h, const std::wstring& text, const Font& font,
                 double alpha, double bgAlpha) {
  GraphicsPath path;
  RoundRectPath(path, x, y, w, h, h / 2.2f);
  SolidBrush bg(Col(0x181A20, bgAlpha * alpha));
  g.FillPath(&bg, &path);
  Pen border(Col(0xFFFFFF, 0.16 * alpha), 1.0f);
  g.DrawPath(&border, &path);
  StringFormat fmt;
  fmt.SetAlignment(StringAlignmentCenter);
  fmt.SetLineAlignment(StringAlignmentCenter);
  SolidBrush tb(Col(0xFFFFFF, alpha));
  g.DrawString(text.c_str(), -1, &font, RectF(x, y, w, h), &fmt, &tb);
}

static float MeasureW(Graphics& g, const std::wstring& t, const Font& f) {
  StringFormat sf(StringFormat::GenericTypographic());
  RectF out;
  g.MeasureString(t.c_str(), -1, &f, Gdiplus::PointF(0, 0), &sf, &out);
  return out.Width;
}

RectI KeyBarBounds(const Settings& s, const RectI& mon) {
  float h = static_cast<float>(48.0 * s.kvSize), x, y;
  PlaceBox(mon, static_cast<ScreenPos>(s.kvPosition), 10.0f, h, x, y);
  return {mon.l, static_cast<int>(y) - 10, mon.r, static_cast<int>(y + h) + 10};
}

void DrawKeyLabels(Graphics& g, const Settings& s, const KeyLabelQueue& q, double now, const RectI& mon) {
  if (q.empty()) return;
  const double k = s.kvSize, dur = s.kvDurationMs / 1000.0;
  Font font(Family(), static_cast<REAL>(22.0 * k), FontStyleBold, UnitPixel);
  struct Item { std::wstring text; float w; double alpha; };
  std::vector<Item> items;
  float total = 0, gap = static_cast<float>(10.0 * k), h = static_cast<float>(48.0 * k);
  for (const auto& l : q.items()) {
    std::wstring t = plat::Widen(l.text);
    if (l.repeat > 1) t += L"  \u00D7" + std::to_wstring(l.repeat);
    float w = MeasureW(g, t, font) + static_cast<float>(40.0 * k);
    items.push_back({t, (std::max)(w, h), KeyLabelQueue::Alpha(now - l.t, dur) * s.opacity});
    total += items.back().w + gap;
  }
  total -= gap;
  float x, y;
  PlaceBox(mon, static_cast<ScreenPos>(s.kvPosition), total, h, x, y);
  for (const auto& it : items) {
    Pill(g, x, y, it.w, h, it.text, font, it.alpha, 0.88);
    x += it.w + gap;
  }
}

RectI CounterBounds(const Settings& s, const RectI& mon) {
  float x, y;
  PlaceBox(mon, static_cast<ScreenPos>(s.ctPosition), 560.0f, 56.0f, x, y);
  return {static_cast<int>(x) - 8, static_cast<int>(y) - 8, static_cast<int>(x + 560) + 8, static_cast<int>(y + 56) + 8};
}

void DrawCounter(Graphics& g, const Settings& s, const ClickCounter& c, const RectI& mon) {
  Font font(Family(), 20.0f, FontStyleBold, UnitPixel);
  std::wstring t = L"Clicks " + std::to_wstring(c.total());
  if (s.ctShowButtons)
    t += L"   \u2022   L " + std::to_wstring(c.left()) + L"   R " + std::to_wstring(c.right()) + L"   M " +
         std::to_wstring(c.middle()) + L"   \u2022   2\u00D7 " + std::to_wstring(c.doubles());
  float w = (std::min)(MeasureW(g, t, font) + 40.0f, 560.0f), h = 44.0f;
  float x, y;
  PlaceBox(mon, static_cast<ScreenPos>(s.ctPosition), w, h, x, y);
  Pill(g, x, y, w, h, t, font, s.opacity, 0.85);
}

RectI HintBounds(const RectI& mon) {
  return {mon.l + (mon.w() - 1200) / 2, mon.t + 20, mon.l + (mon.w() + 1200) / 2, mon.t + 84};
}

void DrawHint(Graphics& g, const Settings& s, const std::wstring& text, uint32_t swatch, const RectI& mon) {
  Font font(Family(), 16.0f, FontStyleRegular, UnitPixel);
  float w = (std::min)(MeasureW(g, text, font) + 80.0f, 1180.0f), h = 40.0f;
  float x = mon.l + (mon.w() - w) / 2, y = static_cast<float>(mon.t + 32);
  Pill(g, x, y, w, h, text, font, s.opacity, 0.9);
  SolidBrush dot(Col(swatch, 1.0));
  g.FillEllipse(&dot, x + 16, y + 12, 16.0f, 16.0f);
}

}  // namespace pcs::fx
