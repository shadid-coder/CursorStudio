#include "overlay.hpp"

#include <windowsx.h>

#include <cmath>
#include <cstring>

#include "effects.hpp"
#include "platform.hpp"

using namespace Gdiplus;

namespace pcs {

static const wchar_t* kOverlayClass = L"PCS_Overlay";

LRESULT CALLBACK Overlay::WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (m == WM_NCCREATE) {
    auto* cs = reinterpret_cast<CREATESTRUCTW*>(l);
    SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
    return DefWindowProcW(h, m, w, l);
  }
  auto* self = reinterpret_cast<Overlay*>(GetWindowLongPtrW(h, GWLP_USERDATA));
  switch (m) {
    case WM_ERASEBKGND: return 1;
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_SETCURSOR:
      if (self && self->interactive_) { SetCursor(LoadCursorW(nullptr, IDC_CROSS)); return TRUE; }
      break;
    case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN:
      SetCapture(h);
      [[fallthrough]];
    case WM_MOUSEMOVE: case WM_LBUTTONUP: case WM_RBUTTONUP: case WM_MBUTTONUP:
      if (self && self->interactive_ && self->mouseCb_) {
        self->mouseCb_(m, GET_X_LPARAM(l) + self->rect_.l, GET_Y_LPARAM(l) + self->rect_.t);
      }
      if ((m == WM_LBUTTONUP || m == WM_RBUTTONUP || m == WM_MBUTTONUP) && !(w & (MK_LBUTTON | MK_RBUTTON | MK_MBUTTON)))
        ReleaseCapture();
      return 0;
  }
  return DefWindowProcW(h, m, w, l);
}

bool Overlay::Create(HINSTANCE inst, const RectI& mon) {
  static bool registered = false;
  if (!registered) {
    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof wc;
    wc.lpfnWndProc = &Overlay::WndProc;
    wc.hInstance = inst;
    wc.lpszClassName = kOverlayClass;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    if (!RegisterClassExW(&wc)) return false;
    registered = true;
  }
  rect_ = mon;
  hwnd_ = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
                          kOverlayClass, L"Private Cursor Studio overlay", WS_POPUP, mon.l, mon.t, mon.w(), mon.h(),
                          nullptr, nullptr, inst, this);
  if (!hwnd_) return false;

  BITMAPINFO bi = {};
  bi.bmiHeader.biSize = sizeof bi.bmiHeader;
  bi.bmiHeader.biWidth = mon.w();
  bi.bmiHeader.biHeight = -mon.h();  // top-down
  bi.bmiHeader.biPlanes = 1;
  bi.bmiHeader.biBitCount = 32;
  bi.bmiHeader.biCompression = BI_RGB;
  HDC screen = GetDC(nullptr);
  memDC_ = CreateCompatibleDC(screen);
  void* bits = nullptr;
  dib_ = CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
  ReleaseDC(nullptr, screen);
  if (!memDC_ || !dib_ || !bits) { Destroy(); return false; }
  oldBmp_ = SelectObject(memDC_, dib_);
  bits_ = static_cast<unsigned char*>(bits);
  stride_ = mon.w() * 4;
  std::memset(bits_, 0, static_cast<size_t>(stride_) * static_cast<size_t>(mon.h()));
  bmp_.reset(new Bitmap(mon.w(), mon.h(), stride_, PixelFormat32bppPARGB, bits_));
  g_.reset(new Graphics(bmp_.get()));
  g_->SetSmoothingMode(SmoothingModeAntiAlias);
  g_->SetPixelOffsetMode(PixelOffsetModeHalf);
  g_->SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
  forceFull_ = true;
  prev_ = RectI{};
  Present();  // gives the layered window valid (empty) content
  return true;
}

void Overlay::Destroy() {
  g_.reset();
  bmp_.reset();
  if (memDC_) { if (oldBmp_) SelectObject(memDC_, oldBmp_); DeleteDC(memDC_); }
  if (dib_) DeleteObject(dib_);
  memDC_ = nullptr;
  dib_ = nullptr;
  oldBmp_ = nullptr;
  bits_ = nullptr;
  if (hwnd_) { SetWindowLongPtrW(hwnd_, GWLP_USERDATA, 0); DestroyWindow(hwnd_); hwnd_ = nullptr; }
  visible_ = false;
}

void Overlay::Show(bool v) {
  if (!hwnd_ || v == visible_) return;
  ShowWindow(hwnd_, v ? SW_SHOWNOACTIVATE : SW_HIDE);
  visible_ = v;
  if (v) { forceFull_ = true; RaiseTopmost(); }
}

void Overlay::RaiseTopmost() {
  if (hwnd_ && visible_)
    SetWindowPos(hwnd_, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

void Overlay::SetInteractive(bool on) {
  if (!hwnd_ || on == interactive_) return;
  interactive_ = on;
  LONG_PTR ex = GetWindowLongPtrW(hwnd_, GWL_EXSTYLE);
  if (on) ex &= ~static_cast<LONG_PTR>(WS_EX_TRANSPARENT); else ex |= WS_EX_TRANSPARENT;
  SetWindowLongPtrW(hwnd_, GWL_EXSTYLE, ex);
  SetWindowPos(hwnd_, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_FRAMECHANGED);
  forceFull_ = true;  // base layer changes (alpha 1 so the window can be hit-tested)
}

void Overlay::ClearRect(const RectI& v, unsigned pixel) {
  int l = v.l - rect_.l, t = v.t - rect_.t, w = v.w(), h = v.h();
  if (w <= 0 || h <= 0) return;
  for (int y = 0; y < h; ++y) {
    unsigned char* row = bits_ + static_cast<size_t>(t + y) * static_cast<size_t>(stride_) + static_cast<size_t>(l) * 4;
    if (pixel == 0) std::memset(row, 0, static_cast<size_t>(w) * 4);
    else { unsigned* p = reinterpret_cast<unsigned*>(row); for (int x = 0; x < w; ++x) p[x] = pixel; }
  }
}

void Overlay::Present() {
  if (!hwnd_) return;
  GdiFlush();
  POINT dst = {rect_.l, rect_.t}, src = {0, 0};
  SIZE sz = {rect_.w(), rect_.h()};
  BLENDFUNCTION bf = {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
  UPDATELAYEREDWINDOWINFO info = {};
  info.cbSize = sizeof info;
  info.hdcDst = nullptr;
  info.pptDst = &dst;
  info.psize = &sz;
  info.hdcSrc = memDC_;
  info.pptSrc = &src;
  info.crKey = 0;
  info.pblend = &bf;
  info.dwFlags = ULW_ALPHA;
  info.prcDirty = nullptr;
  if (!UpdateLayeredWindowIndirect(hwnd_, &info)) {
    static int warned = 0;
    if (warned++ < 3) plat::Log("UpdateLayeredWindow (annotation layer) failed (error %lu)", GetLastError());
  }
}

void Overlay::Render(const Settings& s, const Annotations& ann, double now) {
  if (!hwnd_ || !visible_ || !g_) return;
  RectI cur = Intersect(ann.empty() ? RectI{} : ann.Bounds(), rect_);
  RectI dirty = forceFull_ ? rect_ : Intersect(Union(prev_, cur), rect_);
  if (dirty.empty()) { prev_ = cur; return; }
  forceFull_ = false;
  ClearRect(dirty, interactive_ ? 0x01000000u : 0u);  // alpha 1 keeps the window hit-testable in drawing mode
  Graphics& g = *g_;
  g.ResetTransform();
  g.SetClip(Rect(dirty.l - rect_.l, dirty.t - rect_.t, dirty.w(), dirty.h()));
  g.TranslateTransform(static_cast<REAL>(-rect_.l), static_cast<REAL>(-rect_.t));
  for (const auto& st : ann.strokes()) fx::DrawStroke(g, st, Annotations::Alpha(st, now, s.dwFadeSeconds) * s.opacity);
  g.ResetClip();
  Present();
  prev_ = cur;
}

}  // namespace pcs
