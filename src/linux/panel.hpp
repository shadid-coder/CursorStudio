// Control panel window (plain X11 window drawn with Cairo): effect toggles, main sliders, presets, quick actions, Exit.
#pragma once
#include <string>

#include "../core/settings.hpp"
#include "xsprite.hpp"

namespace pcs::lx {

class LxApp;

class Panel {
 public:
  Panel(LxApp& app, XCtx& x) : app_(app), x_(x) {}
  ~Panel();
  bool Create();
  void Show();
  void Hide();
  bool visible() const { return visible_; }
  bool Owns(Window w) const { return w == win_; }
  void Handle(const XEvent& ev);
  void Tick(double now);   // refreshes live numbers about twice a second while visible
  void Redraw();

 private:
  struct Ui;
  void Draw(cairo_t* cr);
  LxApp& app_;
  XCtx& x_;
  Window win_ = 0;
  cairo_surface_t* surf_ = nullptr;
  int w_ = 800, h_ = 800;
  bool visible_ = false;
  double lastDraw_ = 0;
  int mx_ = 0, my_ = 0;
  bool down_ = false, clicked_ = false;
  int active_ = -1;
  Atom wmDelete_ = 0;
};

}  // namespace pcs::lx
