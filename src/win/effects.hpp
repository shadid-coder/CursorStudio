// GDI+ drawing routines for every visual effect. Shared by the live overlay and the dashboard preview,
// so what the user previews is exactly what is rendered on screen.
#pragma once
#include <string>

#include "../core/anim.hpp"
#include "../core/annotations.hpp"
#include "../core/settings.hpp"
#include "winheaders.hpp"

namespace pcs::fx {

Gdiplus::Color Col(uint32_t rgb, double alpha01);
const Gdiplus::FontFamily* Family();
void RoundRectPath(Gdiplus::GraphicsPath& p, float x, float y, float w, float h, float r);

double RippleDurationSec(const Settings& s);
double TrailLifeSec(const Settings& s);

// fade: extra opacity multiplier (used by the idle-hide feature)
void DrawHighlight(Gdiplus::Graphics& g, const Settings& s, double cx, double cy, double now, bool l, bool r, bool m, double fade = 1.0);
RectI HighlightBounds(const Settings& s, double cx, double cy);
void DrawRipple(Gdiplus::Graphics& g, const Settings& s, const Ripple& rp, double now);
RectI RippleBounds(const Settings& s, const Ripple& rp);
void DrawTrail(Gdiplus::Graphics& g, const Settings& s, const Trail& t, double now);
RectI TrailBounds(const Settings& s, const Trail& t);
void DrawStroke(Gdiplus::Graphics& g, const Stroke& st, double alpha);

// Positioned HUD elements (monitor rect is in virtual-screen coordinates).
void DrawKeyLabels(Gdiplus::Graphics& g, const Settings& s, const KeyLabelQueue& q, double now, const RectI& mon);
RectI KeyBarBounds(const Settings& s, const RectI& mon);
void DrawCounter(Gdiplus::Graphics& g, const Settings& s, const ClickCounter& c, const RectI& mon);
RectI CounterBounds(const Settings& s, const RectI& mon);
void DrawHint(Gdiplus::Graphics& g, const Settings& s, const std::wstring& text, uint32_t swatch, const RectI& mon);
RectI HintBounds(const RectI& mon);

}  // namespace pcs::fx
