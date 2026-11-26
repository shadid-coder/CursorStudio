// Screen-annotation model (pen, highlighter, arrow, rectangle, ellipse). Pure data + math.
#pragma once
#include <cstdint>
#include <vector>

#include "anim.hpp"

namespace pcs {

enum class Tool { Pen = 0, Highlighter = 1, Arrow = 2, Rect = 3, Ellipse = 4 };

struct Stroke {
  Tool tool = Tool::Pen;
  uint32_t color = 0xFF0000;
  double width = 4;
  std::vector<PointF> pts;
  double endedAt = -1;  // < 0 while still being drawn
};

class Annotations {
 public:
  static constexpr size_t kMaxStrokes = 400, kMaxPoints = 4000;

  void Begin(Tool t, uint32_t color, double width, PointF p, double now) {
    (void)now;
    if (strokes_.size() >= kMaxStrokes) strokes_.erase(strokes_.begin());
    Stroke s;
    s.tool = t; s.color = color; s.width = width;
    s.pts.push_back(p);
    if (t != Tool::Pen && t != Tool::Highlighter) s.pts.push_back(p);
    strokes_.push_back(std::move(s));
    drawing_ = true;
  }
  void Add(PointF p) {
    if (!drawing_ || strokes_.empty()) return;
    Stroke& s = strokes_.back();
    if (s.tool == Tool::Pen || s.tool == Tool::Highlighter) {
      const PointF& l = s.pts.back();
      double dx = p.x - l.x, dy = p.y - l.y;
      if (dx * dx + dy * dy < 2.25 || s.pts.size() >= kMaxPoints) return;
      s.pts.push_back(p);
    } else s.pts[1] = p;
  }
  void End(double now) {
    if (!drawing_ || strokes_.empty()) return;
    strokes_.back().endedAt = now;
    drawing_ = false;
  }
  bool Undo() {
    if (strokes_.empty()) return false;
    strokes_.pop_back();
    drawing_ = false;
    return true;
  }
  void Clear() { strokes_.clear(); drawing_ = false; }
  bool empty() const { return strokes_.empty(); }
  bool drawing() const { return drawing_; }
  const std::vector<Stroke>& strokes() const { return strokes_; }

  // fadeSeconds <= 0 disables fading. Finished strokes fade out over 0.6 s after the delay.
  static double Alpha(const Stroke& s, double now, double fadeSeconds) {
    if (fadeSeconds <= 0 || s.endedAt < 0) return 1.0;
    double age = now - s.endedAt - fadeSeconds;
    return age <= 0 ? 1.0 : Clamp01(1.0 - age / 0.6);
  }
  // Removes strokes that finished fading. Returns true if anything was removed.
  bool PruneFaded(double now, double fadeSeconds) {
    if (fadeSeconds <= 0) return false;
    size_t before = strokes_.size();
    for (size_t i = 0; i < strokes_.size();) {
      if (strokes_[i].endedAt >= 0 && Alpha(strokes_[i], now, fadeSeconds) <= 0.0)
        strokes_.erase(strokes_.begin() + static_cast<long>(i));
      else ++i;
    }
    return strokes_.size() != before;
  }
  // Conservative bounds of everything, padded by each stroke's width.
  RectI Bounds() const {
    RectI out;
    for (const auto& s : strokes_) {
      if (s.pts.empty()) continue;
      double x0 = s.pts[0].x, x1 = x0, y0 = s.pts[0].y, y1 = y0;
      for (const auto& p : s.pts) {
        x0 = (std::min)(x0, p.x); x1 = (std::max)(x1, p.x);
        y0 = (std::min)(y0, p.y); y1 = (std::max)(y1, p.y);
      }
      int pad = static_cast<int>(std::ceil(s.width * 3.0)) + 6;  // arrow heads + antialiasing
      out = Union(out, RectI{static_cast<int>(std::floor(x0)) - pad, static_cast<int>(std::floor(y0)) - pad,
                             static_cast<int>(std::ceil(x1)) + pad, static_cast<int>(std::ceil(y1)) + pad});
    }
    return out;
  }
 private:
  std::vector<Stroke> strokes_;
  bool drawing_ = false;
};

}  // namespace pcs
