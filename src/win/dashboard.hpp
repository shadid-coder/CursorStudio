// The premium dashboard window (custom-drawn with GDI+, DPI aware, dark/light themes).
#pragma once
#include <memory>
#include <string>
#include <vector>

#include "../core/anim.hpp"
#include "ui.hpp"
#include "winheaders.hpp"

namespace pcs {

class App;

class Dashboard {
 public:
  explicit Dashboard(App& app);
  ~Dashboard();
  bool Create(HINSTANCE inst);
  void Show();
  void Hide();
  bool visible() const;
  void Invalidate();
  void ApplyWindowSettings();  // capture-exclusion etc.

 private:
  static LRESULT CALLBACK Proc(HWND, UINT, WPARAM, LPARAM);
  LRESULT Handle(HWND, UINT, WPARAM, LPARAM);
  void OnPaint();
  void Repaint();  // synchronous repaint after input so one-frame UI events are consumed
  void DrawFrame(Gdiplus::Graphics& g, float W, float H);
  void DrawSidebar(float H);
  void DrawHeader(float W);
  void DrawPreview(Gdiplus::Graphics& g, const Gdiplus::RectF& area);
  bool OnShortcutKey(UINT vk);
  void CaptureForegroundApp();
  void PickColor();

  void PageHome();
  void PageEffects();
  void PageDrawing();
  void PageKeys();
  void PagePresets();
  void PageShortcuts();
  void PagePrivacy();
  void PageSettings();

  bool Pct(const wchar_t* label, double& v, double lo, double hi);
  bool PositionRows(const wchar_t* vLabel, const wchar_t* hLabel, int& pos);
  int ChipLines(const std::vector<std::wstring>& labels);
  int ChipFlow(const std::vector<std::wstring>& labels, int selected);

  App& app_;
  HWND hwnd_ = nullptr;
  ui::Ui ui_;
  ui::Theme dark_, light_;
  const ui::Theme* theme_ = nullptr;
  float scale_ = 1.0f;
  int page_ = 0;
  float scroll_[8] = {};
  float contentH_ = 0;
  Gdiplus::RectF contentVp_;
  std::unique_ptr<Gdiplus::Bitmap> back_;
  int backW_ = 0, backH_ = 0;
  double lastPaint_ = 0;
  bool timerOn_ = false, tracking_ = false;
  int captureIndex_ = -1;
  std::wstring presetName_;
  uint32_t* pickTarget_ = nullptr;
  int fgCountdown_ = 0;
  Gdiplus::Graphics* g_ = nullptr;
  // preview simulation
  Trail pTrail_;
  RippleSet pRip_;
  double pNext_ = 0;
  int pClick_ = 0;
};

}  // namespace pcs
