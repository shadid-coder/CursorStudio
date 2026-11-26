#include "xsprite.hpp"

#include <X11/extensions/shape.h>

#include <cstdlib>
#include <cstring>

namespace pcs::lx {

bool OpenX(XCtx& x, const char* display) {
  x.dpy = XOpenDisplay(display);
  if (!x.dpy) return false;
  x.scr = DefaultScreen(x.dpy);
  x.root = RootWindow(x.dpy, x.scr);
  XVisualInfo vi;
  if (XMatchVisualInfo(x.dpy, x.scr, 32, TrueColor, &vi)) {
    x.vis = vi.visual;
    x.cmap = XCreateColormap(x.dpy, x.root, x.vis, AllocNone);
    x.argb = true;
  }
  Atom cm = XInternAtom(x.dpy, "_NET_WM_CM_S0", False);
  x.compositor = XGetSelectionOwner(x.dpy, cm) != None;
  x.screen = RectI{0, 0, DisplayWidth(x.dpy, x.scr), DisplayHeight(x.dpy, x.scr)};
  int ev, er;
  if (!XShapeQueryExtension(x.dpy, &ev, &er)) x.argb = false;  // click-through needs the SHAPE extension
  return true;
}

void CloseX(XCtx& x) {
  if (x.dpy) {
    if (x.cmap) XFreeColormap(x.dpy, x.cmap);
    XCloseDisplay(x.dpy);
  }
  x = XCtx{};
}

bool XSprite::Create(XCtx& x) {
  if (!x.argb) return false;
  x_ = &x;
  XSetWindowAttributes a;
  std::memset(&a, 0, sizeof a);
  a.override_redirect = True;  // no window-manager frame, always above normal windows, never takes focus
  a.colormap = x.cmap;
  a.border_pixel = 0;
  a.background_pixel = 0;
  a.event_mask = 0;
  win_ = XCreateWindow(x.dpy, x.root, 0, 0, 1, 1, 0, 32, InputOutput, x.vis,
                       CWOverrideRedirect | CWColormap | CWBorderPixel | CWBackPixel | CWEventMask, &a);
  if (!win_) return false;
  XShapeCombineRectangles(x.dpy, win_, ShapeInput, 0, 0, nullptr, 0, ShapeSet, Unsorted);  // empty input region = click-through
  surf_ = cairo_xlib_surface_create(x.dpy, win_, x.vis, 1, 1);
  rect_ = RectI{0, 0, 1, 1};
  return surf_ != nullptr;
}

void XSprite::Destroy() {
  if (cr_) { cairo_destroy(cr_); cr_ = nullptr; }
  if (surf_) { cairo_surface_destroy(surf_); surf_ = nullptr; }
  if (win_ && x_ && x_->dpy) XDestroyWindow(x_->dpy, win_);
  win_ = 0;
  visible_ = false;
}

cairo_t* XSprite::Begin(const RectI& r) {
  if (!win_ || r.empty()) return nullptr;
  if (cr_) { cairo_destroy(cr_); cr_ = nullptr; }
  if (r.w() != rect_.w() || r.h() != rect_.h()) {
    XMoveResizeWindow(x_->dpy, win_, r.l, r.t, static_cast<unsigned>(r.w()), static_cast<unsigned>(r.h()));
    cairo_xlib_surface_set_size(surf_, r.w(), r.h());
  } else if (r.l != rect_.l || r.t != rect_.t) {
    XMoveWindow(x_->dpy, win_, r.l, r.t);
  }
  rect_ = r;
  cr_ = cairo_create(surf_);
  cairo_set_operator(cr_, CAIRO_OPERATOR_CLEAR);
  cairo_paint(cr_);
  cairo_set_operator(cr_, CAIRO_OPERATOR_OVER);
  cairo_translate(cr_, -r.l, -r.t);
  cairo_set_antialias(cr_, CAIRO_ANTIALIAS_BEST);
  return cr_;
}

void XSprite::Commit() {
  if (cr_) { cairo_destroy(cr_); cr_ = nullptr; }
  if (surf_) cairo_surface_flush(surf_);
  if (!visible_ && win_) { XMapWindow(x_->dpy, win_); visible_ = true; }
}

void XSprite::MoveTo(int x, int y) {
  if (!win_ || !visible_ || (x == rect_.l && y == rect_.t)) return;
  rect_ = {x, y, x + rect_.w(), y + rect_.h()};
  XMoveWindow(x_->dpy, win_, x, y);
}

void XSprite::Hide() {
  if (win_ && visible_) XUnmapWindow(x_->dpy, win_);
  visible_ = false;
}

void XSprite::Raise() {
  if (win_ && visible_) XRaiseWindow(x_->dpy, win_);
}

void XSprite::SetInteractive(bool on, long eventMask) {
  if (!win_ || on == interactive_) return;
  interactive_ = on;
  if (on) XShapeCombineMask(x_->dpy, win_, ShapeInput, 0, 0, None, ShapeSet);  // whole window receives input
  else XShapeCombineRectangles(x_->dpy, win_, ShapeInput, 0, 0, nullptr, 0, ShapeSet, Unsorted);
  XSelectInput(x_->dpy, win_, on ? eventMask : 0);
}

void XSprite::SetShape(const XRectangle* rects, int n) {
  if (win_) XShapeCombineRectangles(x_->dpy, win_, ShapeBounding, 0, 0, const_cast<XRectangle*>(rects), n, ShapeSet, Unsorted);
}

void XSprite::ClearShape() {
  if (win_) XShapeCombineMask(x_->dpy, win_, ShapeBounding, 0, 0, None, ShapeSet);
}

}  // namespace pcs::lx
