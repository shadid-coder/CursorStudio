// Cairo drawing routines for every visual effect (Linux). Pure drawing: no X11 calls, so they can be unit-tested on an
// off-screen image surface. Mirrors src/win/effects.cpp, so both platforms look the same.
#pragma once
#include <cairo.h>

#include <string>

#include "../core/anim.hpp"
#include "../core/annotations.hpp"
#include "../core/settings.hpp"

namespace pcs::lx {

void SetRgba(cairo_t* cr, uint32_t rgb, double alpha);
double RippleDurationSec(const Settings& s);
double TrailLifeSec(const Settings& s);

RectI HighlightBounds(const Settings& s, double cx, double cy);
void DrawHighlight(cairo_t* cr, const Settings& s, double cx, double cy, double now, bool l, bool r, bool m, double fade = 1.0);
RectI RippleBounds(const Settings& s, const Ripple& rp);
void DrawRipple(cairo_t* cr, const Settings& s, const Ripple& rp, double now);
RectI TrailBounds(const Settings& s, const Trail& t);
void DrawTrail(cairo_t* cr, const Settings& s, const Trail& t, double now);
void DrawStroke(cairo_t* cr, const Stroke& st, double alpha);

RectI KeyBarBounds(const Settings& s, const RectI& mon);
void DrawKeyLabels(cairo_t* cr, const Settings& s, const KeyLabelQueue& q, double now, const RectI& mon);
RectI CounterBounds(const Settings& s, const RectI& mon);
void DrawCounter(cairo_t* cr, const Settings& s, const ClickCounter& c, const RectI& mon);
RectI HintBounds(const RectI& mon);
void DrawHint(cairo_t* cr, const Settings& s, const std::string& text, uint32_t swatch, const RectI& mon);

// Soft-edged spotlight hole painted into a surface whose origin is (sq.l, sq.t) in screen coordinates.
void DrawSpotHole(cairo_t* cr, const Settings& s, double cx, double cy);

}  // namespace pcs::lx
