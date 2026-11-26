// Tiny immediate-mode UI toolkit rendered with GDI+ (dark/light themes, animated switches and sliders).
// Widgets are drawn and handled in the same call; they mutate the bound value and return true on change.
#pragma once
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

#include "winheaders.hpp"

namespace pcs::ui {

struct Theme {
  Gdiplus::Color bg, sidebar, card, cardHi, text, dim, accent, accent2, border, track, danger, ok, warn;
};
Theme DarkTheme();
Theme LightTheme();

struct Input {
  float mx = -1, my = -1;
  bool down = false, pressed = false, released = false;  // pressed/released are one-frame events
  float wheel = 0;                                       // one-frame
  std::wstring typed;                                    // one-frame characters (WM_CHAR)
  int key = 0;                                           // one-frame virtual key (WM_KEYDOWN) for text fields
};

enum class BtnStyle { Primary, Ghost, Danger };
enum class Icon { Home, Effects, Draw, Keys, Presets, Shortcuts, Settings, Shield };

class Ui {
 public:
  void Begin(Gdiplus::Graphics* g, const Theme* th, double now, float dt);
  void EndFrame();

  // ---- layout (logical pixels) ----
  void SetColumn(float x, float w, float top) { cx_ = x; cw_ = w; y_ = top; }
  void SetViewport(const Gdiplus::RectF& vp) { vp_ = vp; }
  float y() const { return y_; }
  float InnerX() const { return ix_; }
  float InnerW() const { return iw_; }
  void Space(float h) { y_ += h; }
  void PageTitle(const wchar_t* title, const wchar_t* subtitle);
  void CardBegin(const wchar_t* title, float rows);
  void CardEnd();

  // ---- widgets (return true when the value changed / button clicked) ----
  bool Toggle(const wchar_t* label, bool& v, const wchar_t* desc = nullptr);
  bool SliderD(const wchar_t* label, double& v, double lo, double hi, const wchar_t* unit, int decimals);
  bool SliderI(const wchar_t* label, int& v, int lo, int hi, const wchar_t* unit);
  bool Segmented(const wchar_t* label, int& v, const std::vector<const wchar_t*>& options);
  bool Swatches(const wchar_t* label, uint32_t& color);
  bool RowButton(const wchar_t* label, const wchar_t* text, BtnStyle style = BtnStyle::Ghost, float width = 150,
                 const wchar_t* desc = nullptr, int statusDot = 0);  // statusDot: 0 none, 1 ok, 2 problem
  bool TextInput(const wchar_t* label, std::wstring& value, size_t maxChars, const wchar_t* hint);
  void InfoRow(const wchar_t* label, const std::wstring& value);
  void Note(const std::wstring& text, bool warn = false);
  bool Button(const Gdiplus::RectF& r, const wchar_t* text, BtnStyle style = BtnStyle::Primary);
  bool Chip(const Gdiplus::RectF& r, const wchar_t* text, bool selected);
  bool NavItem(const Gdiplus::RectF& r, Icon icon, const wchar_t* label, bool selected);

  // ---- drawing helpers usable by the dashboard ----
  void Text(const std::wstring& s, const Gdiplus::RectF& r, float size, bool bold, const Gdiplus::Color& c,
            Gdiplus::StringAlignment h = Gdiplus::StringAlignmentNear,
            Gdiplus::StringAlignment v = Gdiplus::StringAlignmentCenter);
  void FillRound(const Gdiplus::RectF& r, float radius, const Gdiplus::Color& c);
  void StrokeRound(const Gdiplus::RectF& r, float radius, const Gdiplus::Color& c, float w = 1.0f);
  void DrawIcon(Icon icon, const Gdiplus::RectF& r, const Gdiplus::Color& c);
  bool Hot(const Gdiplus::RectF& r) const;
  float TextWidth(const std::wstring& s, float size, bool bold);

  Input in;
  bool changed = false;     // any widget changed a value this frame
  bool animating = false;   // something is still animating => request another frame
  uint32_t* pendingColor = nullptr;  // set when the user clicked the "custom colour" swatch
  uint32_t focusId = 0;     // text field focus
  const Theme& theme() const { return *th_; }
  Gdiplus::Graphics* g() { return g_; }

 private:
  uint32_t Id(const wchar_t* label) const;
  bool Click(uint32_t id, const Gdiplus::RectF& r);
  float Anim(uint32_t id, float target, float speed = 14.0f);
  const Gdiplus::Font& F(float size, bool bold);

  Gdiplus::Graphics* g_ = nullptr;
  const Theme* th_ = nullptr;
  double now_ = 0;
  float dt_ = 0.016f;
  Gdiplus::RectF vp_;
  float cx_ = 0, cw_ = 0, y_ = 0;
  float ix_ = 0, iw_ = 0;  // inner column inside a card
  float cardTop_ = 0, cardH_ = 0;
  uint32_t active_ = 0;
  uint32_t salt_ = 0;
  std::unordered_map<uint32_t, float> anim_;
  std::unordered_map<int, Gdiplus::Font*> fonts_;

 public:
  void SetSalt(uint32_t s) { salt_ = s; }
  ~Ui();
};

}  // namespace pcs::ui
