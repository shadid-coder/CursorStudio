#include "sprite.hpp"

#include <cstring>

#include "platform.hpp"

using namespace Gdiplus;

namespace pcs {

namespace {
const wchar_t* kSpriteClass = L"PCS_Sprite";
const wchar_t* kBandClass = L"PCS_DimBand";

LRESULT CALLBACK SpriteProc(HWND h, UINT m, WPARAM w, LPARAM l) {
  switch (m) {
    case WM_ERASEBKGND: return 1;
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
  }
  return DefWindowProcW(h, m, w, l);
}
}  // namespace

// ---------------------------------------------------------------- Sprite
bool Sprite::Create(HINSTANCE inst) {
  static bool registered = false;
  if (!registered) {
    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof wc;
    wc.lpfnWndProc = &SpriteProc;
    wc.hInstance = inst;
    wc.lpszClassName = kSpriteClass;
    if (!RegisterClassExW(&wc)) return false;
    registered = true;
  }
  hwnd_ = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, kSpriteClass,
                          L"Private Cursor Studio sprite", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, inst, nullptr);
  return hwnd_ != nullptr;
}

void Sprite::FreeSurface() {
  g_.reset();
  bmp_.reset();
  if (memDC_) { if (oldBmp_) SelectObject(memDC_, oldBmp_); DeleteDC(memDC_); }
  if (dib_) DeleteObject(dib_);
  memDC_ = nullptr;
  dib_ = nullptr;
  oldBmp_ = nullptr;
  bits_ = nullptr;
  capW_ = capH_ = 0;
}

void Sprite::Destroy() {
  FreeSurface();
  if (hwnd_) { DestroyWindow(hwnd_); hwnd_ = nullptr; }
  visible_ = false;
}

bool Sprite::EnsureSurface(int w, int h) {
  if (dib_ && w <= capW_ && h <= capH_) return true;
  const int nw = (std::max)(w, capW_), nh = (std::max)(h, capH_);
  FreeSurface();
  BITMAPINFO bi = {};
  bi.bmiHeader.biSize = sizeof bi.bmiHeader;
  bi.bmiHeader.biWidth = nw;
  bi.bmiHeader.biHeight = -nh;  // top-down
  bi.bmiHeader.biPlanes = 1;
  bi.bmiHeader.biBitCount = 32;
  bi.bmiHeader.biCompression = BI_RGB;
  HDC screen = GetDC(nullptr);
  memDC_ = CreateCompatibleDC(screen);
  void* bits = nullptr;
  dib_ = CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
  ReleaseDC(nullptr, screen);
  if (!memDC_ || !dib_ || !bits) { FreeSurface(); return false; }
  oldBmp_ = SelectObject(memDC_, dib_);
  bits_ = static_cast<unsigned char*>(bits);
  capW_ = nw;
  capH_ = nh;
  bmp_.reset(new Bitmap(nw, nh, nw * 4, PixelFormat32bppPARGB, bits_));
  g_.reset(new Graphics(bmp_.get()));
  g_->SetSmoothingMode(SmoothingModeAntiAlias);
  g_->SetPixelOffsetMode(PixelOffsetModeHalf);
  g_->SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
  return true;
}

Graphics* Sprite::Begin(const RectI& r) {
  if (!hwnd_ || r.empty()) return nullptr;
  // Grow with some slack so a slowly growing trail does not reallocate every frame.
  if (!EnsureSurface(r.w() + (r.w() > capW_ ? 16 : 0), r.h() + (r.h() > capH_ ? 16 : 0))) return nullptr;
  rect_ = r;
  const size_t rowBytes = static_cast<size_t>(r.w()) * 4, stride = static_cast<size_t>(capW_) * 4;
  for (int y = 0; y < r.h(); ++y) std::memset(bits_ + static_cast<size_t>(y) * stride, 0, rowBytes);
  g_->ResetClip();
  g_->ResetTransform();
  g_->SetClip(Rect(0, 0, r.w(), r.h()));
  g_->TranslateTransform(static_cast<REAL>(-r.l), static_cast<REAL>(-r.t));
  return g_.get();
}

void Sprite::Commit() {
  if (!hwnd_ || !memDC_ || rect_.empty()) return;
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
    if (warned++ < 3) plat::Log("UpdateLayeredWindow failed (error %lu)", GetLastError());
    return;
  }
  if (!visible_) {
    ShowWindow(hwnd_, SW_SHOWNOACTIVATE);
    visible_ = true;
  }
}

void Sprite::MoveTo(int x, int y) {
  if (!hwnd_ || !visible_) return;
  if (x == rect_.l && y == rect_.t) return;
  rect_ = {x, y, x + rect_.w(), y + rect_.h()};
  SetWindowPos(hwnd_, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

void Sprite::Hide() {
  if (hwnd_ && visible_) ShowWindow(hwnd_, SW_HIDE);
  visible_ = false;
}

void Sprite::Raise() {
  if (hwnd_ && visible_) SetWindowPos(hwnd_, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

// ---------------------------------------------------------------- DimBand
LRESULT CALLBACK DimBand::WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (m == WM_NCCREATE) {
    SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams));
    return DefWindowProcW(h, m, w, l);
  }
  auto* self = reinterpret_cast<DimBand*>(GetWindowLongPtrW(h, GWLP_USERDATA));
  switch (m) {
    case WM_ERASEBKGND:
      if (self && self->brush_) {
        RECT rc;
        GetClientRect(h, &rc);
        FillRect(reinterpret_cast<HDC>(w), &rc, self->brush_);
      }
      return 1;
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
  }
  return DefWindowProcW(h, m, w, l);
}

bool DimBand::Create(HINSTANCE inst) {
  static bool registered = false;
  if (!registered) {
    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof wc;
    wc.lpfnWndProc = &DimBand::WndProc;
    wc.hInstance = inst;
    wc.lpszClassName = kBandClass;
    if (!RegisterClassExW(&wc)) return false;
    registered = true;
  }
  hwnd_ = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, kBandClass,
                          L"Private Cursor Studio dim", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, inst, this);
  return hwnd_ != nullptr;
}

void DimBand::Destroy() {
  if (hwnd_) { SetWindowLongPtrW(hwnd_, GWLP_USERDATA, 0); DestroyWindow(hwnd_); hwnd_ = nullptr; }
  if (brush_) { DeleteObject(brush_); brush_ = nullptr; }
  shown = false;
}

void DimBand::SetLook(uint32_t rgb, int alpha255) {
  if (!hwnd_) return;
  alpha255 = Clamp(alpha255, 1, 255);
  if (rgb != rgb_) {
    if (brush_) DeleteObject(brush_);
    Rgb c = Unpack(rgb);
    brush_ = CreateSolidBrush(RGB(c.r, c.g, c.b));
    rgb_ = rgb;
    InvalidateRect(hwnd_, nullptr, TRUE);
  }
  if (alpha255 != alpha_) {
    SetLayeredWindowAttributes(hwnd_, 0, static_cast<BYTE>(alpha255), LWA_ALPHA);
    alpha_ = alpha255;
  }
}

void DimBand::Raise() {
  if (hwnd_ && shown) SetWindowPos(hwnd_, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

}  // namespace pcs
