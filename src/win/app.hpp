// Application controller: lifecycle, tray icon, global hotkeys, overlays, input hooks, frame loop.
#pragma once
#include <memory>
#include <string>
#include <vector>

#include "../core/anim.hpp"
#include "../core/annotations.hpp"
#include "../core/settings.hpp"
#include "../core/store.hpp"
#include "engine.hpp"
#include "input.hpp"
#include "platform.hpp"
#include "winheaders.hpp"

namespace pcs {

class Dashboard;

class App {
 public:
  App();
  ~App();
  int Run(HINSTANCE inst, const std::wstring& cmdLine);

  // ---- API used by the dashboard / tray ----
  Settings& settings() { return s_; }
  const plat::Paths& paths() const { return paths_; }
  PresetStore& presets() { return *presets_; }
  HINSTANCE instance() const { return inst_; }
  HICON icon() const { return icon_; }
  HICON iconSmall() const { return iconSmall_ ? iconSmall_ : icon_; }
  void OnSettingsEdited();
  void ApplyPreset(const std::string& name);
  bool SaveUserPreset(const std::string& name, std::string* err);
  bool DeleteUserPreset(const std::string& name);
  std::vector<std::string> AllPresetNames();
  void TogglePresentation();
  void ToggleDraw();
  void TogglePanic();
  void ResetCounter();
  void UndoStroke();
  void ClearStrokes();
  void ShowDashboard();
  void Quit();
  void ResetAllSettings();
  bool SetHotkey(size_t index, const std::string& text, std::string* err);
  void ExcludeApp(const std::string& exeLower);
  void Toast(const std::wstring& text, double seconds = 4.0);
  std::wstring ToastText() const;

  bool presentation() const { return presentation_; }
  bool drawing() const { return drawMode_; }
  bool panic() const { return panic_; }
  bool HotkeyRegistered(size_t i) const { return i < hkOk_.size() && hkOk_[i]; }
  ClickCounter counter() const { return engine_.counter(); }
  double renderMs() const { return engine_.averageFrameMs(); }
  double renderFps() const { return engine_.framesPerSecond(); }
  bool mouseHookActive() const { return input_.mouseHookActive(); }
  bool keyboardHookActive() const { return input_.keyboardHookActive(); }
  int monitorCount() const { return engine_.monitorCount(); }
  std::wstring loadNote;  // shown once if settings had to be repaired

 private:
  static LRESULT CALLBACK MainProc(HWND, UINT, WPARAM, LPARAM);
  LRESULT HandleMessage(HWND, UINT, WPARAM, LPARAM);
  bool CreateMainWindow();
  void AddTray();
  void RemoveTray();
  void UpdateTrayTip();
  void ShowTrayMenu();
  void RegisterHotkeys();
  void UnregisterHotkeys();
  void RegisterDrawHotkeys(bool on);
  void OnHotkey(int id);
  void PushToEngine();
  void UpdateHooks();
  void SetDrawMode(bool on);
  bool Master() const { return s_.masterEnabled && !panic_; }
  void SaveNow();
  void RestoreFromPresentation();

  HINSTANCE inst_ = nullptr;
  HWND msgWnd_ = nullptr;
  HICON icon_ = nullptr, iconSmall_ = nullptr;
  ULONG_PTR gdiToken_ = 0;
  UINT taskbarCreated_ = 0;
  bool running_ = false, trayAdded_ = false;

  plat::Paths paths_;
  Settings s_;
  Settings presBackup_;
  std::unique_ptr<PresetStore> presets_;
  bool presentation_ = false, panic_ = false, drawMode_ = false;
  bool dirtySave_ = false;
  double lastEdit_ = 0, toastUntil_ = 0;
  std::wstring toast_;

  InputThread input_;
  Engine engine_;
  std::unique_ptr<Dashboard> dashboard_;

  std::vector<bool> hkOk_;
  bool drawHotkeysOn_ = false;
  bool autostartKnown_ = false;
};

}  // namespace pcs
