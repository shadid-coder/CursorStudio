// Small click-through, always-on-top, per-pixel-alpha windows ("sprites") - the building blocks of the v1.2 render engine.
//
// Why sprites: the v1.0/1.1 design kept ONE window per monitor covering the whole screen and re-pushed a large dirty
// rectangle to the compositor on every cursor move. That is slow (and not smooth) at 1080p/4K. A sprite is only as big as
// the effect it shows (e.g. 130x130 px for the cursor ring), and moving it is a single cheap SetWindowPos - the
// compositor (DWM) just translates an already-uploaded texture, exactly like moving a normal window.
#pragma once
#include <memory>

#include "../core/anim.hpp"
#include "winheaders.hpp"

namespace pcs {

class Sprite {
 public:
  Sprite() = default;
  ~Sprite() { Destroy(); }
  Sprite(const Sprite&) = delete;
  Sprite& operator=(const Sprite&) = delete;

  bool Create(HINSTANCE inst);
  void Destroy();

  // Prepares the pixel surface for the given rectangle (virtual-desktop coordinates), clears it to transparent and
  // returns a Graphics whose origin is the virtual desktop origin: draw with the same coordinates as the cursor.
  // Returns nullptr when the surface could not be created.
  Gdiplus::Graphics* Begin(const RectI& rect);
  // Pushes the surface to the screen at the rectangle given to Begin (and shows the window if it was hidden).
  void Commit();
  // Moves the window without touching its pixels (cheap).
  void MoveTo(int x, int y);
  void Hide();
  void Raise();
  bool visible() const { return visible_; }
  const RectI& rect() const { return rect_; }
  HWND hwnd() const { return hwnd_; }

 private:
  bool EnsureSurface(int w, int h);
  void FreeSurface();

  HWND hwnd_ = nullptr;
  RectI rect_;
  HDC memDC_ = nullptr;
  HBITMAP dib_ = nullptr;
  HGDIOBJ oldBmp_ = nullptr;
  unsigned char* bits_ = nullptr;
  int capW_ = 0, capH_ = 0;
  std::unique_ptr<Gdiplus::Bitmap> bmp_;
  std::unique_ptr<Gdiplus::Graphics> g_;
  bool visible_ = false;
};

// A solid-colour, constant-alpha, click-through window (used for the four dimming bands around the spotlight hole).
// Resizing/moving it never repaints per-pixel data, so the spotlight costs almost nothing per frame.
class DimBand {
 public:
  DimBand() = default;
  ~DimBand() { Destroy(); }
  DimBand(const DimBand&) = delete;
  DimBand& operator=(const DimBand&) = delete;
  bool Create(HINSTANCE inst);
  void Destroy();
  void SetLook(uint32_t rgb, int alpha255);  // no-op when unchanged
  HWND hwnd() const { return hwnd_; }
  bool shown = false;  // maintained by the caller (engine) together with DeferWindowPos
  void Raise();

 private:
  static LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);
  HWND hwnd_ = nullptr;
  HBRUSH brush_ = nullptr;
  uint32_t rgb_ = 0xFFFFFFFFu;
  int alpha_ = -1;
};

}  // namespace pcs
