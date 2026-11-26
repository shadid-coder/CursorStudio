// The render engine (v1.2). Runs on its OWN thread so that the cursor effects stay smooth no matter what the
// dashboard / tray / settings thread is doing (e.g. while the dashboard window is being dragged or repainted).
//
//  * every effect is a small sprite window (highlight, each ripple, trail, zoom lens, HUD pills) or a cheap solid band
//    (spotlight dimming) - moving them is a single SetWindowPos, never a full-screen redraw;
//  * the cursor is sampled once per display refresh (paced with DwmFlush) and extrapolated a few ms ahead to cancel
//    the unavoidable one-frame compositor delay;
//  * all state (ripples, trail, key labels, click counter, annotations) is owned by this thread. Other threads only
//    post settings / events / commands through a small mutex-guarded mailbox.
#pragma once
#include <atomic>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

#include "../core/anim.hpp"
#include "../core/annotations.hpp"
#include "../core/settings.hpp"
#include "input.hpp"
#include "overlay.hpp"
#include "sprite.hpp"
#include "winheaders.hpp"

namespace pcs {

class Engine {
 public:
  enum class Cmd { UndoStroke, ClearStrokes, ResetCounter, ClearTransient, RebuildMonitors };

  Engine() = default;
  ~Engine() { Stop(); }
  Engine(const Engine&) = delete;
  Engine& operator=(const Engine&) = delete;

  bool Start(HINSTANCE inst);
  void Stop();

  // ---- thread-safe API (any thread) ----
  void SetSettings(const Settings& s);
  void SetState(bool master, bool panic, bool drawMode);
  void PostInput(const InputEvent& e);
  void Post(Cmd c);
  ClickCounter counter() const;
  int monitorCount() const { return monCount_; }
  double averageFrameMs() const { return frameMs_; }   // CPU time spent rendering one frame
  double framesPerSecond() const { return fps_; }

 private:
  void Run();
  void Init();
  void Shutdown();
  void RebuildMonitors();
  void Mailbox();
  bool Step(double now, double dt);
  void Pace();
  void RaiseAll();
  void HideAll();
  void PumpMessages();

  void UpdateHighlight(double now);
  void UpdateRipples(double now);
  void UpdateTrail(double now);
  void UpdateSpotlight();
  void UpdateZoom();
  void UpdateHud(double now);
  void UpdateAnnotations(double now);
  void OnDrawMouse(UINT msg, int x, int y);
  void PublishCounter();
  int MonitorAt(int x, int y) const;
  RectI CursorMonitor() const { return mons_.empty() ? virt_ : mons_[static_cast<size_t>(cursorMon_)]; }
  RectI EffectArea() const { return s_.monitorMode == static_cast<int>(MonitorMode::All) ? virt_ : CursorMonitor(); }
  std::wstring DrawHintText() const;
  bool EnsureCapture(int w, int h);
  void FreeCapture();

  // ---- mailbox (guarded by mu_) ----
  mutable std::mutex mu_;
  Settings pendingS_;
  bool hasPendingS_ = false;
  bool pMaster_ = true, pPanic_ = false, pDraw_ = false, hasPendingState_ = false;
  std::vector<InputEvent> inq_;
  std::vector<Cmd> cmdq_;
  mutable std::mutex cmu_;
  ClickCounter counterSnap_;

  // ---- thread plumbing ----
  std::thread thread_;
  HINSTANCE inst_ = nullptr;
  HANDLE wake_ = nullptr, ready_ = nullptr;
  std::atomic<bool> quit_{false}, started_{false}, initOk_{false};
  std::atomic<int> monCount_{0};
  std::atomic<double> frameMs_{0}, fps_{0};
  void* dwmFlush_ = nullptr;  // dwmapi!DwmFlush, resolved at runtime (no link dependency)

  // ---- render-thread state ----
  Settings s_;
  uint64_t sv_ = 1;  // bumps whenever settings change (sprites redraw when it changes)
  bool master_ = true, panic_ = false, draw_ = false, dirty_ = true, hidden_ = true;
  RippleSet ripples_;
  Trail trail_;
  ClickCounter counter_;
  uint64_t counterVer_ = 1;
  KeyLabelQueue keys_;
  Annotations ann_;
  CursorPredictor pred_;
  PointF smooth_, lastCur_, rawCur_;
  bool haveCursor_ = false, l_ = false, r_ = false, m_ = false;
  double lastActivity_ = 0, lastRaise_ = 0, lastFrame_ = 0, avgInterval_ = 1.0 / 60.0, fade_ = 1.0, lastFpsT_ = 0;
  int fpsCount_ = 0;
  double renderCost_ = 0;
  int cursorMon_ = 0;
  std::vector<RectI> mons_;
  RectI virt_;

  Sprite hl_, trailS_, hole_, zoomS_, keysS_, counterS_, hintS_;
  std::vector<std::unique_ptr<Sprite>> rip_;
  DimBand band_[4];
  std::vector<std::unique_ptr<Overlay>> ov_;
  bool spotOn_ = false;
  unsigned long long hlSig_ = 0, holeSig_ = 0, counterSig_ = 0, hintSig_ = 0;
  // zoom capture surface
  HDC capDC_ = nullptr;
  HBITMAP capDib_ = nullptr;
  HGDIOBJ capOld_ = nullptr;
  unsigned char* capBits_ = nullptr;
  int capW_ = 0, capH_ = 0;
  bool prevNeed_ = false;  // render one extra frame after activity ends so the last state is cleared
};

}  // namespace pcs
