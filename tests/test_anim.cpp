#include "../src/core/anim.hpp"
#include "../src/core/annotations.hpp"
#include "test_framework.hpp"

using namespace pcs;

TEST(easing_bounds) {
  CHECK_NEAR(EaseOutCubic(0), 0, 1e-9);
  CHECK_NEAR(EaseOutCubic(1), 1, 1e-9);
  CHECK_NEAR(EaseOutCubic(-5), 0, 1e-9);
  CHECK_NEAR(EaseOutCubic(7), 1, 1e-9);
  CHECK_NEAR(EaseInOutSine(0.5), 0.5, 1e-9);
}

TEST(hsv_primaries) {
  auto r = HsvToRgb(0, 1, 1); CHECK(r.r == 255 && r.g == 0 && r.b == 0);
  auto g = HsvToRgb(120, 1, 1); CHECK(g.r == 0 && g.g == 255 && g.b == 0);
  auto b = HsvToRgb(240, 1, 1); CHECK(b.r == 0 && b.g == 0 && b.b == 255);
  auto w = HsvToRgb(-120, 1, 1); CHECK(w.b == 255);  // negative hue wraps
}

TEST(smoothing_snap_and_converge) {
  PointF c{0, 0}, t{100, 0};
  CHECK_NEAR(SmoothFollow(c, t, 0.016, 0).x, 100, 1e-9);
  PointF p = c;
  for (int i = 0; i < 200; ++i) p = SmoothFollow(p, t, 0.016, 0.5);
  CHECK_NEAR(p.x, 100, 0.01);
  PointF q = SmoothFollow(c, t, 0.016, 0.5);
  CHECK(q.x > 0 && q.x < 100);
}

TEST(ripples_expire_and_cap) {
  RippleSet rs;
  rs.Add(1, 1, Button::Left, 0.0);
  rs.Add(2, 2, Button::Right, 0.5);
  rs.Prune(0.7, 0.6);
  CHECK_EQ(rs.items().size(), size_t{1});
  rs.Prune(2.0, 0.6);
  CHECK(rs.empty());
  for (int i = 0; i < 100; ++i) rs.Add(i, i, Button::Left, 0);
  CHECK_EQ(rs.items().size(), RippleSet::kMax);
  CHECK_NEAR(RippleSet::Progress(Ripple{0, 0, Button::Left, 1.0}, 1.3, 0.6), 0.5, 1e-9);
}

TEST(trail_ages_jitter_filtered_capped) {
  Trail t;
  t.Add(0, 0, 0.0);
  t.Add(0.5, 0.5, 0.01);       // jitter ignored
  CHECK_EQ(t.points().size(), size_t{1});
  t.Add(10, 0, 0.1);
  t.Add(20, 0, 0.2);
  t.Prune(0.55, 0.4);
  CHECK_EQ(t.points().size(), size_t{1});
  for (int i = 0; i < 2000; ++i) t.Add(i * 5.0, 0, 1.0);
  CHECK(t.points().size() <= Trail::kMax);
}

TEST(click_counter_counts_and_double_clicks) {
  ClickCounter c;
  c.OnClick(Button::Left, 0.0, 100, 100);
  c.OnClick(Button::Left, 0.2, 101, 100);   // double
  c.OnClick(Button::Left, 0.3, 101, 100);   // third click: starts a new chain, not another double
  c.OnClick(Button::Left, 2.0, 101, 100);   // too late
  c.OnClick(Button::Right, 2.1, 0, 0);
  c.OnClick(Button::Middle, 2.2, 0, 0);
  CHECK_EQ(c.left(), 4);
  CHECK_EQ(c.doubles(), 1);
  CHECK_EQ(c.right(), 1);
  CHECK_EQ(c.middle(), 1);
  CHECK_EQ(c.total(), 6);
  c.OnClick(Button::Left, 10.0, 0, 0);
  c.OnClick(Button::Left, 10.1, 50, 50);    // too far apart
  CHECK_EQ(c.doubles(), 1);
  c.Reset();
  CHECK_EQ(c.total(), 0);
  CHECK_EQ(c.doubles(), 0);
}

TEST(key_label_queue_coalesces_trims_and_fades) {
  KeyLabelQueue q;
  q.Add("Ctrl+C", 0.0, 3);
  q.Add("Ctrl+C", 0.5, 3);
  CHECK_EQ(q.items().size(), size_t{1});
  CHECK_EQ(q.items().back().repeat, 2);
  q.Add("Ctrl+V", 0.6, 3); q.Add("F5", 0.7, 3); q.Add("Esc", 0.8, 3);
  CHECK_EQ(q.items().size(), size_t{3});
  q.Prune(10.0, 1.8);
  CHECK(q.empty());
  CHECK_NEAR(KeyLabelQueue::Alpha(0.1, 2.0), 1.0, 1e-9);
  CHECK(KeyLabelQueue::Alpha(1.9, 2.0) < 0.5);
  CHECK_NEAR(KeyLabelQueue::Alpha(2.0, 2.0), 0.0, 1e-9);
}

TEST(zoom_source_rect_stays_inside_bounds) {
  RectI screen{0, 0, 1920, 1080};
  for (int cx : {-50, 0, 5, 960, 1915, 5000})
    for (int cy : {-50, 0, 5, 540, 1075, 5000}) {
      RectI r = ZoomSourceRect(cx, cy, 140, 2.5, screen);
      CHECK(r.l >= 0 && r.t >= 0 && r.r <= 1920 && r.b <= 1080);
      CHECK_EQ(r.w(), r.h());
      CHECK_EQ(r.w(), 112);
    }
  RectI tiny{0, 0, 50, 50};
  RectI r = ZoomSourceRect(25, 25, 400, 1.25, tiny);
  CHECK(r.w() <= 50);
  RectI off{-1920, 0, 0, 1080};  // monitor left of primary
  RectI r2 = ZoomSourceRect(-1000, 500, 100, 2.0, off);
  CHECK(r2.l >= -1920 && r2.r <= 0);
}

TEST(spotlight_rings_monotonic) {
  auto rings = SpotlightRings(0.3, 0.7, 10);
  CHECK(rings.size() == 11);
  CHECK_NEAR(rings.front().second, 0.7, 1e-9);   // outermost = full dim
  CHECK_NEAR(rings.back().second, 0.0, 1e-9);    // innermost = clear
  for (size_t i = 1; i < rings.size(); ++i) {
    CHECK(rings[i].first <= rings[i - 1].first);
    CHECK(rings[i].second <= rings[i - 1].second + 1e-12);
  }
  CHECK_EQ(SpotlightRings(0.0, 0.7).size(), size_t{1});
}

TEST(arrow_head_geometry) {
  auto h = ArrowHead({0, 0}, {100, 0}, 4);
  CHECK_NEAR(h[0].x, 100, 1e-9);
  CHECK(h[1].x < 100 && h[2].x < 100);
  CHECK_NEAR(h[1].y, -h[2].y, 1e-9);
  auto z = ArrowHead({5, 5}, {5, 5}, 4);  // degenerate: must not produce NaN
  CHECK(z[1].x == 5 && z[1].y == 5);
}

TEST(rect_helpers) {
  RectI a{0, 0, 10, 10}, b{5, 5, 20, 20};
  CHECK(Union(a, b).r == 20);
  CHECK(Intersect(a, b).l == 5);
  CHECK(Intersect(a, RectI{50, 50, 60, 60}).empty());
  CHECK(Union(RectI{}, a).r == 10);
  CHECK(CircleBounds(10, 10, 5).l == 5);
}

TEST(annotations_pen_and_shapes) {
  Annotations a;
  a.Begin(Tool::Pen, 0xFF0000, 5, {0, 0}, 0);
  a.Add({0.5, 0.5});             // jitter ignored
  a.Add({10, 10});
  a.Add({20, 20});
  a.End(1.0);
  CHECK_EQ(a.strokes()[0].pts.size(), size_t{3});
  a.Begin(Tool::Rect, 0, 3, {5, 5}, 1);
  a.Add({50, 60});
  a.Add({80, 90});               // shapes only keep start + current
  a.End(2.0);
  CHECK_EQ(a.strokes()[1].pts.size(), size_t{2});
  CHECK_NEAR(a.strokes()[1].pts[1].x, 80, 1e-9);
  RectI b = a.Bounds();
  CHECK(b.l < 0 && b.r > 80 && b.b > 90);
  CHECK(a.Undo());
  CHECK_EQ(a.strokes().size(), size_t{1});
  a.Clear();
  CHECK(a.empty());
  CHECK(!a.Undo());
  CHECK(a.Bounds().empty());
}

TEST(annotations_fade_and_prune) {
  Annotations a;
  a.Begin(Tool::Pen, 0, 3, {0, 0}, 0);
  a.Add({10, 10});
  CHECK_NEAR(Annotations::Alpha(a.strokes()[0], 99, 2), 1.0, 1e-9);  // still drawing: never fades
  a.End(1.0);
  CHECK_NEAR(Annotations::Alpha(a.strokes()[0], 2.0, 2), 1.0, 1e-9);
  double mid = Annotations::Alpha(a.strokes()[0], 3.3, 2);
  CHECK(mid > 0 && mid < 1);
  CHECK(!a.PruneFaded(2.0, 2));
  CHECK(a.PruneFaded(10.0, 2));
  CHECK(a.empty());
  Annotations b;
  b.Begin(Tool::Pen, 0, 3, {0, 0}, 0); b.Add({10, 10}); b.End(0);
  CHECK(!b.PruneFaded(1000, 0));  // fade disabled keeps strokes forever
}

TEST(annotations_limits) {
  Annotations a;
  for (int i = 0; i < 1000; ++i) { a.Begin(Tool::Pen, 0, 1, {0, 0}, 0); a.End(0); }
  CHECK(a.strokes().size() <= Annotations::kMaxStrokes);
  a.Begin(Tool::Pen, 0, 1, {0, 0}, 0);
  for (int i = 1; i < 20000; ++i) a.Add({i * 3.0, 0});
  CHECK(a.strokes().back().pts.size() <= Annotations::kMaxPoints);
}

TEST(idle_fade_curve) {
  CHECK_NEAR(IdleFade(100, 0), 1.0, 1e-12);        // feature off
  CHECK_NEAR(IdleFade(-5, 3), 1.0, 1e-12);         // negative idle (clock hiccup) never hides
  CHECK_NEAR(IdleFade(2.9, 3), 1.0, 1e-12);
  CHECK_NEAR(IdleFade(3.3, 3, 0.6), 0.5, 1e-9);
  CHECK_NEAR(IdleFade(3.6, 3, 0.6), 0.0, 1e-9);
  CHECK_NEAR(IdleFade(1000, 3), 0.0, 1e-12);
  CHECK(IdleFade(3.2, 3) > IdleFade(3.4, 3));      // monotonic decreasing
  CHECK_NEAR(IdleFade(5, 3, 0.0), 0.0, 1e-9);      // zero fade time must not divide by zero
}

TEST(cursor_predictor_extrapolates_and_is_safe) {
  CursorPredictor p;
  CHECK_EQ(p.Predict(0.02).x, 0.0);  // no samples yet
  for (int i = 0; i <= 30; ++i) p.Update(i * 10.0, 100.0, i * 0.01);  // 1000 px/s to the right
  PointF a = p.Predict(0.02);
  CHECK(a.x > 300.0 + 10.0);   // ahead of the last sample (300)
  CHECK(a.x < 300.0 + 30.0);   // but not wildly
  CHECK(std::fabs(a.y - 100.0) < 0.5);
  PointF capped = p.Predict(5.0);
  CHECK(capped.x - 300.0 <= 48.0 + 1e-6);  // hard cap
  CursorPredictor still;
  for (int i = 0; i < 20; ++i) still.Update(500.0 + (i % 2) * 0.5, 400.0, i * 0.016);  // jitter only
  CHECK(std::fabs(still.Predict(0.03).x - 500.0) < 1.0);
  still.Update(900.0, 900.0, 10.0);  // long gap resets velocity
  CHECK_EQ(still.Predict(0.03).x, 900.0);
}
