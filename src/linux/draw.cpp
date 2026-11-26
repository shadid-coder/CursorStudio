#include "draw.hpp"

#include <algorithm>
#include <cmath>

namespace pcs::lx {

static const double kPi = 3.14159265358979;

void SetRgba(cairo_t* cr, uint32_t rgb, double alpha) {
  Rgb c = Unpack(rgb);
  cairo_set_source_rgba(cr, c.r / 255.0, c.g / 255.0, c.b / 255.0, Clamp01(alpha));
}

double RippleDurationSec(const Settings& s) { return s.rpDurationMs / 1000.0 / s.speed; }
double TrailLifeSec(const Settings& s) { return s.trLifetimeMs / 1000.0 / s.speed; }

static void Circle(cairo_t* cr, double x, double y, double r) {
  cairo_new_sub_path(cr);
  cairo_arc(cr, x, y, (std::max)(0.0, r), 0, 2 * kPi);
}

// ---------------- highlight ----------------
RectI HighlightBounds(const Settings& s, double cx, double cy) { return CircleBounds(cx, cy, s.hlRadius * 1.1 + s.hlThickness + 26); }

void DrawHighlight(cairo_t* cr, const Settings& s, double cx, double cy, double now, bool l, bool r, bool m, double fade) {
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
  cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
  switch (static_cast<HighlightStyle>(s.hlStyle)) {
    case HighlightStyle::Ring:
    case HighlightStyle::Crosshair: {
      if (fill > 0.001) { Circle(cr, cx, cy, R); SetRgba(cr, col, fill * s.opacity * fade); cairo_fill(cr); }
      Circle(cr, cx, cy, R); SetRgba(cr, col, 0.18 * A); cairo_set_line_width(cr, thick + 10); cairo_stroke(cr);
      Circle(cr, cx, cy, R); SetRgba(cr, col, A); cairo_set_line_width(cr, thick); cairo_stroke(cr);
      if (static_cast<HighlightStyle>(s.hlStyle) == HighlightStyle::Crosshair) {
        cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
        cairo_set_line_width(cr, (std::max)(1.0, thick * 0.6));
        SetRgba(cr, col, A);
        const double gap = R * 0.45, ext = 16.0;
        cairo_move_to(cr, cx - R - ext, cy); cairo_line_to(cr, cx - gap, cy);
        cairo_move_to(cr, cx + gap, cy); cairo_line_to(cr, cx + R + ext, cy);
        cairo_move_to(cr, cx, cy - R - ext); cairo_line_to(cr, cx, cy - gap);
        cairo_move_to(cr, cx, cy + gap); cairo_line_to(cr, cx, cy + R + ext);
        cairo_stroke(cr);
      }
      break;
    }
    case HighlightStyle::Disc: {
      Circle(cr, cx, cy, R); SetRgba(cr, col, (std::max)(0.2, fill + 0.25) * A * 0.9); cairo_fill(cr);
      Circle(cr, cx, cy, R); SetRgba(cr, col, A); cairo_set_line_width(cr, (std::max)(1.0, thick * 0.5)); cairo_stroke(cr);
      break;
    }
    case HighlightStyle::Dashed: {
      if (fill > 0.001) { Circle(cr, cx, cy, R); SetRgba(cr, col, fill * s.opacity * fade); cairo_fill(cr); }
      cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
      SetRgba(cr, col, A);
      cairo_set_line_width(cr, thick);
      const double a0 = std::fmod(now * 90.0 * s.speed * s.hlPulseSpeed, 360.0);
      for (int i = 0; i < 8; ++i) {
        const double s0 = (a0 + i * 45.0) * kPi / 180.0, s1 = (a0 + i * 45.0 + 28.0) * kPi / 180.0;
        cairo_new_sub_path(cr);
        cairo_arc(cr, cx, cy, R, s0, s1);
        cairo_stroke(cr);
      }
      break;
    }
    case HighlightStyle::Laser: {
      const double core = (std::max)(5.0, R * 0.2);
      for (int i = 4; i >= 1; --i) { Circle(cr, cx, cy, core * (1.0 + i * 0.9)); SetRgba(cr, col, 0.07 * (5 - i) * A); cairo_fill(cr); }
      Circle(cr, cx, cy, core); SetRgba(cr, col, A); cairo_fill(cr);
      Circle(cr, cx, cy, core * 0.4); SetRgba(cr, 0xFFFFFF, 0.78 * s.opacity * fade); cairo_fill(cr);
      break;
    }
  }
}

// ---------------- ripple / trail ----------------
RectI RippleBounds(const Settings& s, const Ripple& rp) { return CircleBounds(rp.x, rp.y, s.rpMaxRadius + s.rpThickness + 6); }

void DrawRipple(cairo_t* cr, const Settings& s, const Ripple& rp, double now) {
  const double p = RippleSet::Progress(rp, now, RippleDurationSec(s));
  if (p >= 1.0) return;
  const uint32_t col = rp.button == Button::Left ? s.rpLeftColor : rp.button == Button::Right ? s.rpRightColor : s.rpMidColor;
  const double radius = Lerp(6.0, s.rpMaxRadius, EaseOutCubic(p));
  const double a = s.opacity * s.rpOpacity * std::pow(1.0 - p, 1.4);
  Circle(cr, rp.x, rp.y, radius); SetRgba(cr, col, a * 0.22); cairo_fill(cr);
  Circle(cr, rp.x, rp.y, radius); SetRgba(cr, col, a); cairo_set_line_width(cr, s.rpThickness * (1.0 - 0.6 * p) + 0.5); cairo_stroke(cr);
}

RectI TrailBounds(const Settings& s, const Trail& t) {
  RectI out;
  const int pad = static_cast<int>(std::ceil(s.trWidth)) + 4;
  for (const auto& p : t.points()) out = Union(out, CircleBounds(p.x, p.y, pad));
  return out;
}

void DrawTrail(cairo_t* cr, const Settings& s, const Trail& t, double now) {
  const auto& pts = t.points();
  if (pts.size() < 2) return;
  const double life = TrailLifeSec(s);
  cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
  cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
  for (size_t i = 1; i < pts.size(); ++i) {
    const double age = Clamp01((now - pts[i].t) / life);
    const double a = (1.0 - age) * s.trOpacity * s.opacity;
    if (a <= 0.01) continue;
    uint32_t col = s.trColor;
    if (s.trStyle == static_cast<int>(TrailStyle::Rainbow)) {
      Rgb c = HsvToRgb(std::fmod(pts[i].t * 160.0, 360.0), 0.85, 1.0);
      col = (static_cast<uint32_t>(c.r) << 16) | (static_cast<uint32_t>(c.g) << 8) | c.b;
    }
    SetRgba(cr, col, a);
    cairo_set_line_width(cr, (std::max)(1.0, s.trWidth * (1.0 - age * 0.85)));
    cairo_move_to(cr, pts[i - 1].x, pts[i - 1].y);
    cairo_line_to(cr, pts[i].x, pts[i].y);
    cairo_stroke(cr);
  }
}

// ---------------- annotations ----------------
void DrawStroke(cairo_t* cr, const Stroke& st, double alpha) {
  if (st.pts.empty() || alpha <= 0.0) return;
  const bool marker = st.tool == Tool::Highlighter;
  cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
  cairo_set_line_cap(cr, marker ? CAIRO_LINE_CAP_SQUARE : CAIRO_LINE_CAP_ROUND);
  cairo_set_line_width(cr, st.width);
  switch (st.tool) {
    case Tool::Pen:
    case Tool::Highlighter: {
      if (st.pts.size() == 1) { Circle(cr, st.pts[0].x, st.pts[0].y, st.width / 2); SetRgba(cr, st.color, alpha); cairo_fill(cr); return; }
      SetRgba(cr, st.color, marker ? 0.38 * alpha : alpha);
      cairo_move_to(cr, st.pts[0].x, st.pts[0].y);
      for (size_t i = 1; i < st.pts.size(); ++i) cairo_line_to(cr, st.pts[i].x, st.pts[i].y);
      cairo_stroke(cr);
      break;
    }
    case Tool::Arrow: {
      if (st.pts.size() < 2) return;
      auto head = ArrowHead(st.pts[0], st.pts[1], st.width);
      SetRgba(cr, st.color, alpha);
      cairo_move_to(cr, st.pts[0].x, st.pts[0].y);
      cairo_line_to(cr, (head[1].x + head[2].x) / 2, (head[1].y + head[2].y) / 2);
      cairo_stroke(cr);
      cairo_move_to(cr, head[0].x, head[0].y);
      cairo_line_to(cr, head[1].x, head[1].y);
      cairo_line_to(cr, head[2].x, head[2].y);
      cairo_close_path(cr);
      cairo_fill(cr);
      break;
    }
    case Tool::Rect:
    case Tool::Ellipse: {
      if (st.pts.size() < 2) return;
      const double x0 = (std::min)(st.pts[0].x, st.pts[1].x), y0 = (std::min)(st.pts[0].y, st.pts[1].y);
      const double w = std::fabs(st.pts[1].x - st.pts[0].x), h = std::fabs(st.pts[1].y - st.pts[0].y);
      SetRgba(cr, st.color, alpha);
      if (st.tool == Tool::Rect) { cairo_rectangle(cr, x0, y0, w, h); cairo_stroke(cr); }
      else if (w > 0.5 && h > 0.5) {
        cairo_save(cr);
        cairo_translate(cr, x0 + w / 2, y0 + h / 2);
        cairo_scale(cr, w / 2, h / 2);
        cairo_new_sub_path(cr);
        cairo_arc(cr, 0, 0, 1, 0, 2 * kPi);
        cairo_restore(cr);  // restore before stroking so the pen stays round
        cairo_stroke(cr);
      }
      break;
    }
  }
}

// ---------------- HUD ----------------
static void PlaceBox(const RectI& mon, ScreenPos pos, double w, double h, double& x, double& y) {
  const double mx = 48.0, top = 40.0, bottom = 96.0;
  switch (pos) {
    case ScreenPos::BottomCenter: x = mon.l + (mon.w() - w) / 2; y = mon.b - bottom - h; break;
    case ScreenPos::BottomLeft: x = mon.l + mx; y = mon.b - bottom - h; break;
    case ScreenPos::BottomRight: x = mon.r - mx - w; y = mon.b - bottom - h; break;
    case ScreenPos::TopCenter: x = mon.l + (mon.w() - w) / 2; y = mon.t + top; break;
    case ScreenPos::TopLeft: x = mon.l + mx; y = mon.t + top; break;
    default: x = mon.r - mx - w; y = mon.t + top; break;
  }
}

static void SetFont(cairo_t* cr, double px, bool bold) {
  cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, bold ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
  cairo_set_font_size(cr, px);
}
static double TextW(cairo_t* cr, const std::string& t) {
  cairo_text_extents_t e;
  cairo_text_extents(cr, t.c_str(), &e);
  return e.x_advance;
}
static void RoundRect(cairo_t* cr, double x, double y, double w, double h, double r) {
  r = (std::min)(r, (std::min)(w, h) / 2);
  cairo_new_sub_path(cr);
  cairo_arc(cr, x + w - r, y + r, r, -kPi / 2, 0);
  cairo_arc(cr, x + w - r, y + h - r, r, 0, kPi / 2);
  cairo_arc(cr, x + r, y + h - r, r, kPi / 2, kPi);
  cairo_arc(cr, x + r, y + r, r, kPi, 3 * kPi / 2);
  cairo_close_path(cr);
}
static void Pill(cairo_t* cr, double x, double y, double w, double h, const std::string& text, double alpha, double bgAlpha) {
  RoundRect(cr, x, y, w, h, h / 2.2);
  SetRgba(cr, 0x181A20, bgAlpha * alpha);
  cairo_fill_preserve(cr);
  SetRgba(cr, 0xFFFFFF, 0.16 * alpha);
  cairo_set_line_width(cr, 1.0);
  cairo_stroke(cr);
  cairo_text_extents_t e;
  cairo_text_extents(cr, text.c_str(), &e);
  cairo_font_extents_t fe;
  cairo_font_extents(cr, &fe);
  SetRgba(cr, 0xFFFFFF, alpha);
  cairo_move_to(cr, x + (w - e.x_advance) / 2, y + h / 2 + (fe.ascent - fe.descent) / 2);
  cairo_show_text(cr, text.c_str());
}

RectI KeyBarBounds(const Settings& s, const RectI& mon) {
  double h = 48.0 * s.kvSize, x, y;
  PlaceBox(mon, static_cast<ScreenPos>(s.kvPosition), 10.0, h, x, y);
  return {mon.l, static_cast<int>(y) - 10, mon.r, static_cast<int>(y + h) + 10};
}

void DrawKeyLabels(cairo_t* cr, const Settings& s, const KeyLabelQueue& q, double now, const RectI& mon) {
  if (q.empty()) return;
  const double k = s.kvSize, dur = s.kvDurationMs / 1000.0, gap = 10.0 * k, h = 48.0 * k;
  SetFont(cr, 22.0 * k, true);
  struct Item { std::string text; double w, alpha; };
  std::vector<Item> items;
  double total = 0;
  for (const auto& l : q.items()) {
    std::string t = l.text;
    if (l.repeat > 1) t += "  x" + std::to_string(l.repeat);
    const double w = TextW(cr, t) + 40.0 * k;
    items.push_back({t, (std::max)(w, h), KeyLabelQueue::Alpha(now - l.t, dur) * s.opacity});
    total += items.back().w + gap;
  }
  total -= gap;
  double x, y;
  PlaceBox(mon, static_cast<ScreenPos>(s.kvPosition), total, h, x, y);
  for (const auto& it : items) { Pill(cr, x, y, it.w, h, it.text, it.alpha, 0.88); x += it.w + gap; }
}

RectI CounterBounds(const Settings& s, const RectI& mon) {
  double x, y;
  PlaceBox(mon, static_cast<ScreenPos>(s.ctPosition), 560.0, 56.0, x, y);
  return {static_cast<int>(x) - 8, static_cast<int>(y) - 8, static_cast<int>(x + 560) + 8, static_cast<int>(y + 56) + 8};
}

void DrawCounter(cairo_t* cr, const Settings& s, const ClickCounter& c, const RectI& mon) {
  SetFont(cr, 20.0, true);
  std::string t = "Clicks " + std::to_string(c.total());
  if (s.ctShowButtons)
    t += "   |   L " + std::to_string(c.left()) + "   R " + std::to_string(c.right()) + "   M " + std::to_string(c.middle()) +
         "   |   2x " + std::to_string(c.doubles());
  const double w = (std::min)(TextW(cr, t) + 40.0, 560.0), h = 44.0;
  double x, y;
  PlaceBox(mon, static_cast<ScreenPos>(s.ctPosition), w, h, x, y);
  Pill(cr, x, y, w, h, t, s.opacity, 0.85);
}

RectI HintBounds(const RectI& mon) { return {mon.l + (mon.w() - 1200) / 2, mon.t + 20, mon.l + (mon.w() + 1200) / 2, mon.t + 84}; }

void DrawHint(cairo_t* cr, const Settings& s, const std::string& text, uint32_t swatch, const RectI& mon) {
  SetFont(cr, 16.0, false);
  const double w = (std::min)(TextW(cr, text) + 80.0, 1180.0), h = 40.0;
  const double x = mon.l + (mon.w() - w) / 2, y = mon.t + 32;
  Pill(cr, x, y, w, h, text, s.opacity, 0.9);
  Circle(cr, x + 24, y + 20, 8);
  SetRgba(cr, swatch, 1.0);
  cairo_fill(cr);
}

void DrawSpotHole(cairo_t* cr, const Settings& s, double cx, double cy) {
  cairo_set_operator(cr, CAIRO_OPERATOR_SOURCE);
  SetRgba(cr, s.spColor, s.spDim * s.opacity);
  cairo_paint(cr);
  for (const auto& ring : SpotlightRings(s.spFeather, s.spDim * s.opacity)) {
    Circle(cr, cx, cy, s.spRadius * ring.first);
    SetRgba(cr, s.spColor, ring.second);
    cairo_fill(cr);
  }
  cairo_set_operator(cr, CAIRO_OPERATOR_OVER);
}

}  // namespace pcs::lx
