// X11 helpers: ARGB, click-through, always-on-top "sprite" windows drawn with Cairo (needs a compositing window manager,
// which every mainstream X11 desktop - GNOME, KDE, Xfce, Cinnamon, MATE with compositing on - provides).
#pragma once
#include "../core/anim.hpp"
#include "../core/json.hpp"  // must precede the X11 headers (they #define Bool / None)

#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <cairo-xlib.h>
#include <cairo.h>

// Xlib defines a macro with the same name as our privacy-policy function.
#ifdef IsModifierKey
#undef IsModifierKey
#endif

namespace pcs::lx {

struct XCtx {
  Display* dpy = nullptr;
  int scr = 0;
  Window root = 0;
  Visual* vis = nullptr;  // 32-bit ARGB visual
  Colormap cmap = 0;
  bool argb = false;
  bool compositor = false;
  RectI screen;  // whole X screen
};

bool OpenX(XCtx& x, const char* display);
void CloseX(XCtx& x);

class XSprite {
 public:
  XSprite() = default;
  ~XSprite() { Destroy(); }
  XSprite(const XSprite&) = delete;
  XSprite& operator=(const XSprite&) = delete;
  bool Create(XCtx& x);
  void Destroy();
  // Returns a cairo context in SCREEN coordinates (origin = screen origin), cleared to transparent. nullptr on failure.
  cairo_t* Begin(const RectI& r);
  void Commit();                // flush the drawing, show the window
  void MoveTo(int x, int y);    // reposition without redrawing
  void Hide();
  void Raise();
  void SetInteractive(bool on, long eventMask);  // true: receives pointer events; false: fully click-through
  void SetShape(const XRectangle* rects, int n); // limit the visible area (bounding shape), screen-relative to the window
  void ClearShape();
  bool visible() const { return visible_; }
  const RectI& rect() const { return rect_; }
  Window window() const { return win_; }

 private:
  XCtx* x_ = nullptr;
  Window win_ = 0;
  cairo_surface_t* surf_ = nullptr;
  cairo_t* cr_ = nullptr;
  RectI rect_;
  bool visible_ = false, interactive_ = false;
};

}  // namespace pcs::lx
