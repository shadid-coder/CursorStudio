// Pure animation / geometry helpers (no rendering, no OS calls) so they can be unit-tested.
#pragma once
#include <array>
#include <cmath>
#include <deque>
#include <string>
#include <utility>
#include <vector>

#include "util.hpp"

namespace pcs {

struct PointF { double x = 0, y = 0; };
struct RectI {
  int l = 0, t = 0, r = 0, b = 0;
  bool empty() const { return r <= l || b <= t; }
  int w() const { return r - l; }
  int h() const { return b - t; }
  bool contains(int x, int y) const { return x >= l && x < r && y >= t && y < b; }
};
inline RectI Union(const RectI& a, const RectI& b) {
  if (a.empty()) return b;
  if (b.empty()) return a;
  return {(std::min)(a.l, b.l), (std::min)(a.t, b.t), (std::max)(a.r, b.r), (std::max)(a.b, b.b)};
}
inline RectI Intersect(const RectI& a, const RectI& b) {
  RectI r{(std::max)(a.l, b.l), (std::max)(a.t, b.t), (std::min)(a.r, b.r), (std::min)(a.b, b.b)};
  if (r.empty()) return RectI{};
  return r;
}
inline RectI Inflate(const RectI& a, int d) { return {a.l - d, a.t - d, a.r + d, a.b + d}; }
inline RectI CircleBounds(double cx, double cy, double rad) {
  return {static_cast<int>(std::floor(cx - rad)), static_cast<int>(std::floor(cy - rad)),
          static_cast<int>(std::ceil(cx + rad)), static_cast<int>(std::ceil(cy + rad))};
}

inline double EaseOutCubic(double t) { double u = 1.0 - Clamp01(t); return 1.0 - u * u * u; }
inline double EaseInOutSine(double t) { return 0.5 - 0.5 * std::cos(3.14159265358979 * Clamp01(t)); }

struct Rgb { unsigned char r, g, b; };
inline Rgb Unpack(unsigned c) {
  return {static_cast<unsigned char>((c >> 16) & 255), static_cast<unsigned char>((c >> 8) & 255),
          static_cast<unsigned char>(c & 255)};
}
inline Rgb HsvToRgb(double h, double s, double v) {
  h = std::fmod(h, 360.0);
  if (h < 0) h += 360.0;
  double c = v * s, x = c * (1 - std::fabs(std::fmod(h / 60.0, 2.0) - 1)), m = v - c;
  double r = 0, g = 0, b = 0;
  if (h < 60) { r = c; g = x; }
  else if (h < 120) { r = x; g = c; }
  else if (h < 180) { g = c; b = x; }
  else if (h < 240) { g = x; b = c; }
  else if (h < 300) { r = x; b = c; }
  else { r = c; b = x; }
  auto q = [&](double f) { return static_cast<unsigned char>(std::lround(Clamp01(f + m) * 255.0)); };
  return {q(r), q(g), q(b)};
}

// Opacity multiplier for "hide when idle": 1 until delaySec of inactivity, then fades linearly to 0 over fadeSec.
// delaySec <= 0 disables the feature (always 1).
inline double IdleFade(double idleSec, double delaySec, double fadeSec = 0.6) {
  if (delaySec <= 0.0) return 1.0;
  if (idleSec <= delaySec) return 1.0;
  return 1.0 - Clamp01((idleSec - delaySec) / (fadeSec <= 0 ? 0.001 : fadeSec));
}

// Exponential smoothing toward a target. smoothing 0 => snap, 0.9 => very lazy.
inline PointF SmoothFollow(PointF cur, PointF target, double dtSec, double smoothing) {
  if (smoothing <= 0.0 || dtSec <= 0.0) return smoothing <= 0.0 ? target : cur;
  double tau = smoothing * 0.35;
  double a = 1.0 - std::exp(-dtSec / tau);
  return {cur.x + (target.x - cur.x) * a, cur.y + (target.y - cur.y) * a};
}

// Estimates cursor velocity from timestamped samples and extrapolates a short time ahead, which hides the
// 1-2 frame delay between reading the cursor and the overlay reaching the screen. Pure maths (unit-tested).
class CursorPredictor {
 public:
  void Reset() { have_ = false; vx_ = vy_ = 0; }
  void Update(double x, double y, double t) {
    if (!have_ || t - t_ > 0.25) { have_ = true; vx_ = vy_ = 0; }
    else if (t - t_ > 1e-4) {
      double dt = t - t_, ix = (x - x_) / dt, iy = (y - y_) / dt;
      double a = Clamp01(dt / 0.03);  // ~30 ms smoothing constant, frame-rate independent
      vx_ += (ix - vx_) * a;
      vy_ += (iy - vy_) * a;
    }
    x_ = x; y_ = y; t_ = t;
  }
  // leadSec: how far ahead to look. maxPx caps the extrapolation; slow movement is not extrapolated (no jitter).
  PointF Predict(double leadSec, double maxPx = 48.0) const {
    if (!have_) return {x_, y_};
    double speed = std::sqrt(vx_ * vx_ + vy_ * vy_);
    if (speed < 40.0) return {x_, y_};
    double fade = Clamp01((speed - 40.0) / 120.0);  // ramps in so prediction never "switches on" abruptly
    double dx = vx_ * leadSec * fade, dy = vy_ * leadSec * fade;
    double len = std::sqrt(dx * dx + dy * dy);
    if (len > maxPx) { dx *= maxPx / len; dy *= maxPx / len; }
    return {x_ + dx, y_ + dy};
  }
  double speed() const { return std::sqrt(vx_ * vx_ + vy_ * vy_); }
 private:
  bool have_ = false;
  double x_ = 0, y_ = 0, t_ = 0, vx_ = 0, vy_ = 0;
};

enum class Button { Left = 0, Right = 1, Middle = 2 };

struct Ripple { double x, y; Button button; double startSec; };

class RippleSet {
 public:
  static constexpr size_t kMax = 24;
  void Add(double x, double y, Button b, double now) {
    if (r_.size() >= kMax) r_.erase(r_.begin());
    r_.push_back({x, y, b, now});
  }
  void Prune(double now, double durSec) {
    for (size_t i = 0; i < r_.size();) {
      if (now - r_[i].startSec >= durSec) r_.erase(r_.begin() + static_cast<long>(i)); else ++i;
    }
  }
  void Clear() { r_.clear(); }
  bool empty() const { return r_.empty(); }
  const std::vector<Ripple>& items() const { return r_; }
  static double Progress(const Ripple& r, double now, double durSec) {
    return durSec <= 0 ? 1.0 : Clamp01((now - r.startSec) / durSec);
  }
 private:
  std::vector<Ripple> r_;
};

class Trail {
 public:
  struct Pt { double x, y, t; };
  static constexpr size_t kMax = 600;
  void Add(double x, double y, double now) {
    if (!pts_.empty()) {
      double dx = x - pts_.back().x, dy = y - pts_.back().y;
      if (dx * dx + dy * dy < 2.25) return;  // ignore sub-1.5px jitter
    }
    if (pts_.size() >= kMax) pts_.pop_front();
    pts_.push_back({x, y, now});
  }
  void Prune(double now, double lifeSec) {
    while (!pts_.empty() && now - pts_.front().t >= lifeSec) pts_.pop_front();
  }
  void Clear() { pts_.clear(); }
  bool empty() const { return pts_.empty(); }
  const std::deque<Pt>& points() const { return pts_; }
 private:
  std::deque<Pt> pts_;
};

// Counts clicks only (never positions history). Double-click = two left clicks
// within dblSec and dblPx of each other.
class ClickCounter {
 public:
  void OnClick(Button b, double now, int x, int y, double dblSec = 0.5, int dblPx = 4) {
    switch (b) {
      case Button::Left: {
        ++left_;
        bool dbl = chain_ && now - lastT_ <= dblSec && std::abs(x - lastX_) <= dblPx && std::abs(y - lastY_) <= dblPx;
        if (dbl) { ++double_; chain_ = false; }
        else { chain_ = true; lastT_ = now; lastX_ = x; lastY_ = y; }
        break;
      }
      case Button::Right: ++right_; chain_ = false; break;
      case Button::Middle: ++middle_; chain_ = false; break;
    }
  }
  void Reset() { *this = ClickCounter(); }
  int left() const { return left_; }
  int right() const { return right_; }
  int middle() const { return middle_; }
  int doubles() const { return double_; }
  int total() const { return left_ + right_ + middle_; }
 private:
  int left_ = 0, right_ = 0, middle_ = 0, double_ = 0;
  bool chain_ = false;
  double lastT_ = 0;
  int lastX_ = 0, lastY_ = 0;
};

struct KeyLabel { std::string text; double t; int repeat; };
class KeyLabelQueue {
 public:
  void Add(const std::string& text, double now, size_t maxItems) {
    if (!q_.empty() && q_.back().text == text && now - q_.back().t < 1.2) {
      ++q_.back().repeat;
      q_.back().t = now;
    } else q_.push_back({text, now, 1});
    while (q_.size() > (std::max)(size_t{1}, maxItems)) q_.pop_front();
  }
  void Prune(double now, double durSec) {
    while (!q_.empty() && now - q_.front().t >= durSec) q_.pop_front();
  }
  void Clear() { q_.clear(); }
  bool empty() const { return q_.empty(); }
  const std::deque<KeyLabel>& items() const { return q_; }
  static double Alpha(double age, double durSec) {  // fade over final 30 %
    double f = durSec <= 0 ? 1 : age / durSec;
    return f < 0.7 ? 1.0 : Clamp01((1.0 - f) / 0.3);
  }
 private:
  std::deque<KeyLabel> q_;
};

// Source rectangle for the zoom lens: size 2R/factor centred on the cursor, kept inside bounds.
inline RectI ZoomSourceRect(int cx, int cy, int lensRadius, double factor, const RectI& bounds) {
  int side = (std::max)(2, static_cast<int>(std::ceil(2.0 * lensRadius / (std::max)(1.0, factor))));
  side = (std::min)(side, (std::min)(bounds.w(), bounds.h()));
  int l = Clamp(cx - side / 2, bounds.l, bounds.r - side);
  int t = Clamp(cy - side / 2, bounds.t, bounds.b - side);
  return {l, t, l + side, t + side};
}

// Feathered spotlight edge: list of (radius multiplier, dim alpha 0..1) from outermost to innermost.
// Outer edge is fully dim; the innermost ring is fully clear (alpha 0).
inline std::vector<std::pair<double, double>> SpotlightRings(double feather, double dim, int steps = 10) {
  std::vector<std::pair<double, double>> v;
  feather = Clamp01(feather);
  if (feather <= 0.001) { v.push_back({1.0, 0.0}); return v; }
  for (int i = steps; i >= 0; --i) {
    double f = static_cast<double>(i) / steps;  // 1 = outer edge
    v.push_back({1.0 + feather * f, dim * EaseInOutSine(f)});
  }
  return v;
}

// Triangle for an arrow head at b pointing away from a.
inline std::array<PointF, 3> ArrowHead(PointF a, PointF b, double lineWidth) {
  double dx = b.x - a.x, dy = b.y - a.y, len = std::sqrt(dx * dx + dy * dy);
  if (len < 1.0) return {b, b, b};
  double ux = dx / len, uy = dy / len;
  double size = (std::min)(len * 0.6, (std::max)(14.0, lineWidth * 4.0));
  PointF base{b.x - ux * size, b.y - uy * size};
  double wing = size * 0.55;
  return {b, PointF{base.x - uy * wing, base.y + ux * wing}, PointF{base.x + uy * wing, base.y - ux * wing}};
}

}  // namespace pcs
