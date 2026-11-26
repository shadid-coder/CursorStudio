// Per-monitor annotation layer: one full-monitor, per-pixel-alpha window that holds the user's drawings.
// It is hidden while there is nothing to show, click-through normally, and hit-testable only in drawing mode.
// (Cursor effects do NOT live here any more - they are small sprites, see sprite.hpp / engine.hpp.)
#pragma once
#include <functional>
#include <memory>

#include "../core/anim.hpp"
#include "../core/annotations.hpp"
#include "../core/settings.hpp"
#include "winheaders.hpp"

namespace pcs {

class Overlay {
 public:
  using MouseCallback = std::function<void(UINT msg, int vx, int vy)>;
  Overlay() = default;
  ~Overlay() { Destroy(); }
  Overlay(const Overlay&) = delete;
  Overlay& operator=(const Overlay&) = delete;

  bool Create(HINSTANCE inst, const RectI& monitor);
  void Destroy();
  void Show(bool visible);
  void SetInteractive(bool on);  // drawing mode: receive mouse input instead of passing it through
  void ForceFull() { forceFull_ = true; }
  void RaiseTopmost();
  // Redraws only the changed area. Cheap when nothing changed.
  void Render(const Settings& s, const Annotations& ann, double now);
  void SetMouseCallback(MouseCallback cb) { mouseCb_ = std::move(cb); }
  const RectI& rect() const { return rect_; }
  bool visible() const { return visible_; }

 private:
  static LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);
  void ClearRect(const RectI& virtRect, unsigned pixel);
  void Present();

  HWND hwnd_ = nullptr;
  RectI rect_, prev_;
  HDC memDC_ = nullptr;
  HBITMAP dib_ = nullptr;
  HGDIOBJ oldBmp_ = nullptr;
  unsigned char* bits_ = nullptr;
  int stride_ = 0;
  std::unique_ptr<Gdiplus::Bitmap> bmp_;
  std::unique_ptr<Gdiplus::Graphics> g_;
  bool visible_ = false, interactive_ = false, forceFull_ = true;
  MouseCallback mouseCb_;
};

}  // namespace pcs
