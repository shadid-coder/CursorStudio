// Private Cursor Studio for Linux (X11). Single-threaded: poll pointer -> update effects -> sleep until next frame.
#pragma once
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "../core/anim.hpp"
#include "../core/annotations.hpp"
#include "../core/privacy.hpp"
#include "../core/settings.hpp"
#include "../core/store.hpp"
#include <cairo.h>
#include "xsprite.hpp"  // pulls in <X11/Xlib.h> - keep AFTER the core headers (X11 #defines Bool/None)

namespace pcs::lx {

namespace fs = std::filesystem;

struct Paths {
  fs::path exeDir, dataDir, settingsFile, presetsDir, logFile;
  bool portable = false;
};
Paths ResolvePaths();
void Log(const char* fmt, ...);
double NowSec();

class Panel;

class LxApp {
 public:
  LxApp();
  ~LxApp();
  int Run(bool force, bool startHidden);

  // ---- used by the panel ----
  Settings& settings() { return s_; }
  const Paths& paths() const { return paths_; }
  PresetStore& presets() { return *presets_; }
  void OnSettingsEdited();
  void ApplyPreset(const std::string& name);
  std::vector<std::string> AllPresetNames();
  void TogglePresentation();
  void ToggleDraw();
  void TogglePanic();
  void ResetCounter() { counter_.Reset(); ++counterVer_; dirty_ = true; }
  void Quit() { quit_ = true; }
  bool presentation() const { return presentation_; }
  bool drawing() const { return draw_; }
  bool panic() const { return panic_; }
  const ClickCounter& counter() const { return counter_; }
  bool compositor() const { return x_.compositor; }
  bool argb() const { return x_.argb; }
  bool effectsActive() const { return overlaysAllowed_; }
  int monitorCount() const { return static_cast<int>(mons_.size()); }
  double fps() const { return fps_; }
  void RequestPanel() { showPanel_ = true; }
  bool autostart() const;
  void SetAutostart(bool on);

 private:
  void LoadAll();
  void SaveNow();
  void RefreshMonitors();
  void GrabHotkeys();
  void UngrabHotkeys();
  void GrabDrawKeys(bool on);
  void GrabKeyEverywhere(KeySym ks, unsigned mods, bool on);
  void HandleXEvents();
  void OnHotkey(KeySym ks, unsigned state);
  void OnDrawKey(KeySym ks, unsigned state);
  void OnDrawMouse(int type, int x, int y);
  bool Frame(double now, double dt);
  void HideAll();
  void RaiseAll();
  void PollPointer(double now);
  void PollKeyboard(double now);
  ForegroundInfo Foreground();
  void UpdateHighlight(double now);
  void UpdateRipples(double now);
  void UpdateTrail(double now);
  void UpdateSpotlight();
  void UpdateHud(double now);
  void UpdateAnnotations(double now);
  int MonitorAt(int x, int y) const;
  RectI CursorMonitor() const;
  RectI EffectArea() const;
  bool Master() const { return s_.masterEnabled && !panic_; }
  std::string DrawHintText() const;
  void Push();

  XCtx x_;
  Paths paths_;
  Settings s_, presBackup_;
  std::unique_ptr<PresetStore> presets_;
  std::unique_ptr<Panel> panel_;
  bool quit_ = false, showPanel_ = false, presentation_ = false, panic_ = false, draw_ = false, dirty_ = true, dirtySave_ = false;
  bool overlaysAllowed_ = false, hidden_ = true, prevNeed_ = false, drawKeysOn_ = false, grabFailed_ = false;
  double lastEdit_ = 0, lastRaise_ = 0, lastActivity_ = 0, lastMonitors_ = 0, fade_ = 1.0, avgInterval_ = 1.0 / 60.0, fps_ = 0;
  uint64_t sv_ = 1, counterVer_ = 1;

  RippleSet ripples_;
  Trail trail_;
  ClickCounter counter_;
  KeyLabelQueue keys_;
  Annotations ann_;
  CursorPredictor pred_;
  PointF smooth_, lastCur_, rawCur_;
  bool haveCursor_ = false, l_ = false, r_ = false, m_ = false;
  unsigned prevMask_ = 0;
  char prevKeys_[32] = {};
  int cursorMon_ = 0;
  std::vector<RectI> mons_;
  RectI virt_;
  KeyPolicy policy_;

  XSprite hl_, trailS_, hole_, dim_, keysS_, counterS_, hintS_, ann_s_;
  std::vector<std::unique_ptr<XSprite>> rip_;
  unsigned long long hlSig_ = 0, holeSig_ = 0, dimSig_ = 0, counterSig_ = 0, hintSig_ = 0;
  bool spotOn_ = false;
  std::vector<std::pair<KeySym, unsigned>> grabbed_;
};

int RunSelfTest();

}  // namespace pcs::lx
