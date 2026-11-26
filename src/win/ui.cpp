#include "ui.hpp"

#include <cmath>
#include <cstdio>

#include "effects.hpp"
#include "../core/util.hpp"

using namespace Gdiplus;

namespace pcs::ui {

static const float kRow = 48.0f;

Theme DarkTheme() {
  return {Color(255, 15, 17, 23),  Color(255, 20, 22, 30),  Color(255, 27, 30, 40),  Color(255, 36, 40, 53),
          Color(255, 240, 242, 247), Color(255, 140, 147, 165), Color(255, 255, 196, 0), Color(255, 255, 120, 90),
          Color(255, 44, 49, 64),  Color(255, 52, 57, 74),  Color(255, 255, 82, 82),  Color(255, 52, 211, 120),
          Color(255, 255, 184, 77)};
}
Theme LightTheme() {
  return {Color(255, 244, 245, 249), Color(255, 255, 255, 255), Color(255, 255, 255, 255), Color(255, 240, 242, 248),
          Color(255, 24, 27, 36),    Color(255, 112, 118, 136), Color(255, 224, 150, 0),   Color(255, 235, 90, 60),
          Color(255, 226, 229, 238), Color(255, 214, 218, 230), Color(255, 220, 53, 53),   Color(255, 22, 163, 88),
          Color(255, 214, 130, 0)};
}

Ui::~Ui() { for (auto& kv : fonts_) delete kv.second; }

void Ui::Begin(Graphics* g, const Theme* th, double now, float dt) {
  g_ = g; th_ = th; now_ = now; dt_ = dt;
  changed = false;
  animating = false;
  pendingColor = nullptr;
}
void Ui::EndFrame() {
  if (in.released) active_ = 0;
  in.pressed = in.released = false;
  in.wheel = 0;
  in.typed.clear();
  in.key = 0;
}

uint32_t Ui::Id(const wchar_t* label) const {
  uint32_t h = 2166136261u ^ salt_;
  for (const wchar_t* p = label; *p; ++p) { h ^= static_cast<uint32_t>(*p); h *= 16777619u; }
  return h ? h : 1;
}
bool Ui::Hot(const RectF& r) const {
  return in.mx >= r.X && in.mx < r.X + r.Width && in.my >= r.Y && in.my < r.Y + r.Height &&
         in.mx >= vp_.X && in.mx < vp_.X + vp_.Width && in.my >= vp_.Y && in.my < vp_.Y + vp_.Height;
}
bool Ui::Click(uint32_t id, const RectF& r) {
  bool hot = Hot(r);
  if (hot && in.pressed) active_ = id;
  bool clicked = false;
  if (in.released && active_ == id && hot) clicked = true;
  return clicked;
}
float Ui::Anim(uint32_t id, float target, float speed) {
  auto it = anim_.find(id);
  if (it == anim_.end()) it = anim_.emplace(id, target).first;
  float& v = it->second;
  float diff = target - v;
  if (std::fabs(diff) > 0.002f) {
    v += diff * (std::min)(1.0f, dt_ * speed);
    animating = true;
  } else v = target;
  return v;
}
const Font& Ui::F(float size, bool bold) {
  int key = static_cast<int>(size * 4) * 2 + (bold ? 1 : 0);
  auto it = fonts_.find(key);
  if (it == fonts_.end()) it = fonts_.emplace(key, new Font(fx::Family(), size, bold ? FontStyleBold : FontStyleRegular, UnitPixel)).first;
  return *it->second;
}

void Ui::Text(const std::wstring& text, const RectF& r, float size, bool bold, const Color& c, StringAlignment h, StringAlignment v) {
  std::wstring s = text;
  size_t hashes = s.find(L"##");  // "Label##id" gives widgets unique ids without showing the suffix
  if (hashes != std::wstring::npos) s.erase(hashes);
  StringFormat fmt;
  fmt.SetAlignment(h);
  fmt.SetLineAlignment(v);
  fmt.SetTrimming(StringTrimmingEllipsisCharacter);
  fmt.SetFormatFlags(StringFormatFlagsNoWrap);
  SolidBrush b(c);
  g_->DrawString(s.c_str(), -1, &F(size, bold), r, &fmt, &b);
}
float Ui::TextWidth(const std::wstring& s, float size, bool bold) {
  StringFormat sf(StringFormat::GenericTypographic());
  RectF out;
  g_->MeasureString(s.c_str(), -1, &F(size, bold), Gdiplus::PointF(0, 0), &sf, &out);
  return out.Width;
}
void Ui::FillRound(const RectF& r, float radius, const Color& c) {
  GraphicsPath p;
  fx::RoundRectPath(p, r.X, r.Y, r.Width, r.Height, radius);
  SolidBrush b(c);
  g_->FillPath(&b, &p);
}
void Ui::StrokeRound(const RectF& r, float radius, const Color& c, float w) {
  GraphicsPath p;
  fx::RoundRectPath(p, r.X, r.Y, r.Width, r.Height, radius);
  Pen pen(c, w);
  g_->DrawPath(&pen, &p);
}

static Color Mix(const Color& a, const Color& b, float t) {
  auto m = [&](int x, int y) { return static_cast<BYTE>(x + (y - x) * t); };
  return Color(m(a.GetA(), b.GetA()), m(a.GetR(), b.GetR()), m(a.GetG(), b.GetG()), m(a.GetB(), b.GetB()));
}

void Ui::PageTitle(const wchar_t* title, const wchar_t* subtitle) {
  Text(title, RectF(cx_, y_, cw_, 40), 28, true, th_->text);
  Text(subtitle, RectF(cx_, y_ + 38, cw_, 22), 14, false, th_->dim);
  y_ += 78;
}

void Ui::CardBegin(const wchar_t* title, float rows) {
  cardTop_ = y_;
  cardH_ = 54.0f + rows * kRow + 6.0f;
  RectF r(cx_, cardTop_, cw_, cardH_);
  FillRound(r, 14, th_->card);
  StrokeRound(r, 14, th_->border);
  Text(title, RectF(cx_ + 22, cardTop_ + 8, cw_ - 44, 40), 16, true, th_->text);
  ix_ = cx_ + 22;
  iw_ = cw_ - 44;
  y_ = cardTop_ + 54.0f;
}
void Ui::CardEnd() { y_ = cardTop_ + cardH_ + 18.0f; }

bool Ui::Toggle(const wchar_t* label, bool& v, const wchar_t* desc) {
  uint32_t id = Id(label);
  RectF row(ix_, y_, iw_, kRow);
  RectF sw(ix_ + iw_ - 48, y_ + (kRow - 26) / 2, 48, 26);
  bool clicked = Click(id, row);
  if (clicked) { v = !v; changed = true; }
  bool hot = Hot(row);
  if (hot) FillRound(RectF(row.X - 8, row.Y + 2, row.Width + 16, row.Height - 4), 8, Color(18, 255, 255, 255));
  Text(label, RectF(ix_, y_ + (desc ? 5 : 0), iw_ - 70, desc ? 24 : kRow), 15, false, th_->text);
  if (desc) Text(desc, RectF(ix_, y_ + 26, iw_ - 70, 18), 12, false, th_->dim);
  float t = Anim(id, v ? 1.0f : 0.0f);
  FillRound(sw, 13, Mix(th_->track, th_->accent, t));
  float kx = sw.X + 3 + t * 22;
  SolidBrush kb(Color(255, 255, 255, 255));
  g_->FillEllipse(&kb, kx, sw.Y + 3, 20.0f, 20.0f);
  y_ += kRow;
  return clicked;
}

bool Ui::SliderD(const wchar_t* label, double& v, double lo, double hi, const wchar_t* unit, int decimals) {
  uint32_t id = Id(label);
  Text(label, RectF(ix_, y_, iw_ * 0.36f, kRow), 15, false, th_->text);
  float tx = ix_ + iw_ * 0.38f, tw = iw_ * 0.62f - 86, ty = y_ + kRow / 2;
  RectF hit(tx - 8, y_ + 6, tw + 16, kRow - 12);
  if (Hot(hit) && in.pressed) active_ = id;
  bool ch = false;
  if (active_ == id && in.down) {
    double f = Clamp01((in.mx - tx) / tw);
    double nv = lo + f * (hi - lo);
    if (decimals == 0) nv = std::round(nv);
    if (nv != v) { v = nv; ch = true; changed = true; }
  }
  float f = static_cast<float>(Clamp01((v - lo) / (hi - lo)));
  float fa = Anim(id, f, 40.0f);
  FillRound(RectF(tx, ty - 3, tw, 6), 3, th_->track);
  FillRound(RectF(tx, ty - 3, (std::max)(6.0f, tw * fa), 6), 3, th_->accent);
  bool hot = Hot(hit) || active_ == id;
  SolidBrush kb(Color(255, 255, 255, 255));
  float kr = hot ? 10.0f : 8.5f;
  g_->FillEllipse(&kb, tx + tw * fa - kr, ty - kr, 2 * kr, 2 * kr);
  Pen kp(th_->accent, 2.0f);
  g_->DrawEllipse(&kp, tx + tw * fa - kr, ty - kr, 2 * kr, 2 * kr);
  wchar_t buf[48];
  swprintf(buf, 48, L"%.*f%ls", decimals, v, unit ? unit : L"");
  Text(buf, RectF(ix_ + iw_ - 78, y_, 78, kRow), 14, true, th_->dim, StringAlignmentFar);
  y_ += kRow;
  return ch;
}
bool Ui::SliderI(const wchar_t* label, int& v, int lo, int hi, const wchar_t* unit) {
  double d = v;
  bool ch = SliderD(label, d, lo, hi, unit, 0);
  if (ch) v = static_cast<int>(std::lround(d));
  return ch;
}

bool Ui::Segmented(const wchar_t* label, int& v, const std::vector<const wchar_t*>& opts) {
  Text(label, RectF(ix_, y_, iw_ * 0.4f, kRow), 15, false, th_->text);
  float n = static_cast<float>(opts.size());
  float totalW = (std::min)(iw_ * 0.6f, 118.0f * n), segW = totalW / n;
  float x0 = ix_ + iw_ - totalW, y0 = y_ + 8;
  FillRound(RectF(x0, y0, totalW, kRow - 16), 9, th_->track);
  bool ch = false;
  for (size_t i = 0; i < opts.size(); ++i) {
    RectF r(x0 + segW * i + 2, y0 + 2, segW - 4, kRow - 20);
    uint32_t id = Id(label) + static_cast<uint32_t>(i) * 977u;
    if (Click(id, r) && v != static_cast<int>(i)) { v = static_cast<int>(i); ch = true; changed = true; }
    float t = Anim(id, v == static_cast<int>(i) ? 1.0f : 0.0f);
    if (t > 0.01f) FillRound(r, 7, Mix(Color(0, 0, 0, 0), th_->accent, t));
    else if (Hot(r)) FillRound(r, 7, Color(20, 255, 255, 255));
    Text(opts[i], r, 13, true, Mix(th_->dim, Color(255, 20, 20, 20), t), StringAlignmentCenter);
  }
  y_ += kRow;
  return ch;
}

bool Ui::Swatches(const wchar_t* label, uint32_t& color) {
  static const uint32_t pal[] = {0xFFD60A, 0xFF9F0A, 0xFF453A, 0xFF2E93, 0xBF5AF2, 0x0A84FF,
                                 0x64D2FF, 0x30D158, 0x39FF14, 0xFFFFFF, 0x000000};
  Text(label, RectF(ix_, y_, iw_ * 0.3f, kRow), 15, false, th_->text);
  const int n = static_cast<int>(sizeof pal / sizeof pal[0]);
  float d = 24, gap = 9, total = (n + 1) * d + n * gap, x = ix_ + iw_ - total, y0 = y_ + (kRow - d) / 2;
  bool ch = false;
  for (int i = 0; i < n; ++i) {
    RectF r(x + i * (d + gap), y0, d, d);
    uint32_t id = Id(label) + 31u * static_cast<uint32_t>(i + 1);
    if (Click(id, r) && color != pal[i]) { color = pal[i]; ch = true; changed = true; }
    float t = Anim(id, (color == pal[i]) ? 1.0f : (Hot(r) ? 0.4f : 0.0f), 20.0f);
    SolidBrush b(fx::Col(pal[i], 1.0));
    g_->FillEllipse(&b, r.X, r.Y, d, d);
    Pen edge(Color(70, 128, 128, 128), 1.0f);
    g_->DrawEllipse(&edge, r.X, r.Y, d, d);
    if (t > 0.02f) {
      Pen sel(Mix(Color(0, 0, 0, 0), th_->text, t), 2.0f);
      g_->DrawEllipse(&sel, r.X - 4, r.Y - 4, d + 8, d + 8);
    }
  }
  // custom colour: rainbow disc, opens the standard Windows colour picker
  RectF cr(x + n * (d + gap), y0, d, d);
  uint32_t cid = Id(label) + 99991u;
  if (Click(cid, cr)) pendingColor = &color;
  for (int i = 0; i < 6; ++i) {
    Rgb c = HsvToRgb(i * 60.0, 0.85, 1.0);
    SolidBrush b(Color(255, c.r, c.g, c.b));
    g_->FillPie(&b, cr.X, cr.Y, d, d, static_cast<REAL>(i * 60), 60.0f);
  }
  SolidBrush center(fx::Col(color, 1.0));
  g_->FillEllipse(&center, cr.X + 7, cr.Y + 7, d - 14, d - 14);
  y_ += kRow;
  return ch;
}

bool Ui::Button(const RectF& r, const wchar_t* text, BtnStyle style) {
  uint32_t id = Id(text) ^ static_cast<uint32_t>(r.X * 7 + r.Y * 13);
  bool clicked = Click(id, r);
  float t = Anim(id, Hot(r) ? (active_ == id && in.down ? 2.0f : 1.0f) : 0.0f, 18.0f);
  Color base = style == BtnStyle::Primary ? th_->accent : style == BtnStyle::Danger ? th_->danger : th_->track;
  Color fill = Mix(base, Color(255, 255, 255, 255), (std::min)(t, 1.0f) * (style == BtnStyle::Ghost ? 0.06f : 0.16f));
  FillRound(RectF(r.X, r.Y + (t > 1.5f ? 1.0f : 0.0f), r.Width, r.Height), 9, fill);
  Color tc = style == BtnStyle::Ghost ? th_->text : Color(255, 18, 18, 18);
  if (style == BtnStyle::Danger) tc = Color(255, 255, 255, 255);
  Text(text, r, 13.5f, true, tc, StringAlignmentCenter);
  return clicked;
}

bool Ui::RowButton(const wchar_t* label, const wchar_t* text, BtnStyle style, float width, const wchar_t* desc, int dot) {
  Text(label, RectF(ix_, y_ + (desc ? 5 : 0), iw_ - width - 30, desc ? 24 : kRow), 15, false, th_->text);
  if (desc) Text(desc, RectF(ix_, y_ + 26, iw_ - width - 30, 18), 12, false, th_->dim);
  RectF r(ix_ + iw_ - width, y_ + 8, width, kRow - 16);
  bool c = Button(r, text, style);
  if (dot) {
    SolidBrush b(dot == 1 ? th_->ok : th_->danger);
    g_->FillEllipse(&b, r.X - 18, y_ + kRow / 2 - 4, 8.0f, 8.0f);
  }
  y_ += kRow;
  return c;
}

bool Ui::Chip(const RectF& r, const wchar_t* text, bool selected) {
  uint32_t id = Id(text) ^ static_cast<uint32_t>(r.X * 5 + r.Y * 11);
  bool clicked = Click(id, r);
  float t = Anim(id, selected ? 1.0f : 0.0f);
  float h = Anim(id + 1, Hot(r) ? 1.0f : 0.0f, 20.0f);
  Color bg = Mix(Mix(th_->track, th_->cardHi, h), th_->accent, t);
  FillRound(r, r.Height / 2, bg);
  Text(text, r, 13, true, Mix(th_->text, Color(255, 20, 20, 20), t), StringAlignmentCenter);
  return clicked;
}


bool Ui::NavItem(const RectF& r, Icon icon, const wchar_t* label, bool selected) {
  uint32_t id = Id(label) ^ 0x5A5Au;
  bool clicked = Click(id, r);
  float t = Anim(id, selected ? 1.0f : 0.0f);
  float h = Anim(id + 1, Hot(r) ? 1.0f : 0.0f, 20.0f);
  if (t > 0.01f || h > 0.01f) FillRound(r, 10, Mix(Mix(Color(0, 0, 0, 0), th_->cardHi, h), th_->cardHi, t));
  if (t > 0.01f) {
    SolidBrush bar(Mix(Color(0, 0, 0, 0), th_->accent, t));
    g_->FillRectangle(&bar, r.X - 12.0f, r.Y + 10.0f, 4.0f, r.Height - 20.0f);
  }
  Color ic = Mix(th_->dim, th_->accent, t);
  DrawIcon(icon, RectF(r.X + 14, r.Y + (r.Height - 20) / 2, 20, 20), ic);
  Text(label, RectF(r.X + 48, r.Y, r.Width - 56, r.Height), 14.5f, selected, Mix(th_->dim, th_->text, (std::max)(t, h * 0.7f)));
  return clicked;
}

bool Ui::TextInput(const wchar_t* label, std::wstring& value, size_t maxChars, const wchar_t* hint) {
  uint32_t id = Id(label);
  Text(label, RectF(ix_, y_, iw_ * 0.3f, kRow), 15, false, th_->text);
  RectF r(ix_ + iw_ * 0.32f, y_ + 7, iw_ * 0.68f, kRow - 14);
  if (Hot(r) && in.pressed) { focusId = id; }
  else if (in.pressed && !Hot(r) && focusId == id) focusId = 0;
  bool focused = focusId == id, submitted = false;
  if (focused) {
    for (wchar_t c : in.typed)
      if (c >= 32 && c != 127 && value.size() < maxChars) value += c;
    if (in.key == VK_BACK && !value.empty()) value.pop_back();
    if (in.key == VK_RETURN) submitted = true;
    if (in.key == VK_ESCAPE) focusId = 0;
  }
  FillRound(r, 8, th_->track);
  StrokeRound(r, 8, focused ? th_->accent : th_->border, focused ? 2.0f : 1.0f);
  if (value.empty() && !focused) Text(hint, RectF(r.X + 12, r.Y, r.Width - 24, r.Height), 14, false, th_->dim);
  else {
    std::wstring shown = value;
    if (focused && std::fmod(now_, 1.0) < 0.5) shown += L"|";
    Text(shown, RectF(r.X + 12, r.Y, r.Width - 24, r.Height), 14, false, th_->text);
    if (focused) animating = true;
  }
  y_ += kRow;
  return submitted;
}

void Ui::InfoRow(const wchar_t* label, const std::wstring& value) {
  Text(label, RectF(ix_, y_, iw_ * 0.3f, kRow), 15, false, th_->text);
  Text(value, RectF(ix_ + iw_ * 0.3f, y_, iw_ * 0.7f, kRow), 14, false, th_->dim, StringAlignmentFar);
  y_ += kRow;
}

void Ui::Note(const std::wstring& text, bool warn) {
  RectF r(ix_, y_ + 4, iw_, kRow - 8);
  FillRound(r, 9, warn ? Color(36, 255, 184, 77) : Color(24, 255, 255, 255));
  Text(text, RectF(r.X + 14, r.Y, r.Width - 28, r.Height), 13, false, warn ? th_->warn : th_->dim);
  y_ += kRow;
}

void Ui::DrawIcon(Icon icon, const RectF& r, const Color& c) {
  Pen p(c, 1.8f);
  p.SetStartCap(LineCapRound);
  p.SetEndCap(LineCapRound);
  p.SetLineJoin(LineJoinRound);
  SolidBrush b(c);
  float x = r.X, y = r.Y, w = r.Width, h = r.Height, cx = x + w / 2, cy = y + h / 2;
  switch (icon) {
    case Icon::Home: {
      Gdiplus::PointF roof[3] = {Gdiplus::PointF(x + 1, cy), Gdiplus::PointF(cx, y + 1), Gdiplus::PointF(x + w - 1, cy)};
      g_->DrawLines(&p, roof, 3);
      g_->DrawRectangle(&p, x + 4, cy, w - 8, h / 2 - 1);
      break;
    }
    case Icon::Effects:
      g_->DrawEllipse(&p, x + 2, y + 2, w - 4, h - 4);
      g_->FillEllipse(&b, cx - 2.5f, cy - 2.5f, 5.0f, 5.0f);
      g_->DrawLine(&p, cx, y - 2, cx, y + 3);
      g_->DrawLine(&p, cx, y + h - 3, cx, y + h + 2);
      break;
    case Icon::Draw:
      g_->DrawLine(&p, x + 3, y + h - 3, x + w - 4, y + 4);
      g_->DrawLine(&p, x + w - 4, y + 4, x + w - 1, y + 7);
      g_->DrawLine(&p, x + 2, y + h - 1, x + 8, y + h - 1);
      break;
    case Icon::Keys: {
      GraphicsPath rp;
      fx::RoundRectPath(rp, x + 1, y + 4, w - 2, h - 8, 4);
      g_->DrawPath(&p, &rp);
      for (int i = 0; i < 3; ++i) g_->FillEllipse(&b, x + 5 + i * 5.5f, cy - 1.5f, 3.0f, 3.0f);
      break;
    }
    case Icon::Presets:
      for (int i = 0; i < 3; ++i) {
        float yy = y + 3 + i * (h - 6) / 2;
        g_->DrawLine(&p, x + 1, yy, x + w - 1, yy);
        g_->FillEllipse(&b, x + 3 + (i * 5) % 9, yy - 3, 6.0f, 6.0f);
      }
      break;
    case Icon::Shortcuts: {
      GraphicsPath rp;
      fx::RoundRectPath(rp, x + 2, y + 2, w - 4, h - 4, 5);
      g_->DrawPath(&p, &rp);
      g_->DrawLine(&p, x + 7, cy + 3, cx, cy - 3);
      g_->DrawLine(&p, cx, cy - 3, x + w - 7, cy + 3);
      break;
    }
    case Icon::Settings:
      g_->DrawEllipse(&p, cx - 5, cy - 5, 10.0f, 10.0f);
      for (int i = 0; i < 8; ++i) {
        double a = i * 3.14159265 / 4;
        g_->DrawLine(&p, cx + static_cast<REAL>(std::cos(a) * 7), cy + static_cast<REAL>(std::sin(a) * 7),
                     cx + static_cast<REAL>(std::cos(a) * 10), cy + static_cast<REAL>(std::sin(a) * 10));
      }
      break;
    case Icon::Shield: {
      Gdiplus::PointF s[6] = {Gdiplus::PointF(cx, y), Gdiplus::PointF(x + w - 1, y + 4), Gdiplus::PointF(x + w - 3, cy + 3), Gdiplus::PointF(cx, y + h),
                     Gdiplus::PointF(x + 3, cy + 3), Gdiplus::PointF(x + 1, y + 4)};
      g_->DrawPolygon(&p, s, 6);
      g_->DrawLine(&p, cx - 3.5f, cy + 1, cx - 1, cy + 4);
      g_->DrawLine(&p, cx - 1, cy + 4, cx + 4, cy - 2);
      break;
    }
  }
}

}  // namespace pcs::ui
