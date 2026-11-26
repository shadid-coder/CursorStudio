// Dedicated input thread. Installs low-level hooks ONLY while needed:
//  * mouse hook: button down/up events only (needed for click ripples/counter). Movement is never hooked.
//  * keyboard hook: ONLY while the optional keystroke display is enabled. Events pass through the
//    privacy policy on the hook thread; rejected keys are dropped immediately and never queued.
#pragma once
#include <atomic>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "../core/anim.hpp"
#include "../core/privacy.hpp"
#include "winheaders.hpp"

namespace pcs {

struct InputEvent {
  enum Kind { MouseDown, MouseUp, Key } kind = MouseDown;
  Button button = Button::Left;
  int x = 0, y = 0;
  std::string label;  // display label for Key events (never raw text)
  double t = 0;
};

class InputThread {
 public:
  ~InputThread() { Stop(); }
  // The sink is called on the hook thread for every accepted event; it must be fast and must not block.
  using Sink = std::function<void(const InputEvent&)>;
  bool Start(Sink sink);
  void Stop();
  void SetMouseHook(bool on);
  void SetKeyboardHook(bool on);
  void SetPolicy(const KeyPolicy& p);
  bool mouseHookActive() const { return mouseOn_; }
  bool keyboardHookActive() const { return kbdOn_; }

  // called from hook procedures
  void OnMouse(WPARAM msg, const MSLLHOOKSTRUCT& info);
  void OnKey(WPARAM msg, const KBDLLHOOKSTRUCT& info);

 private:
  void Run();
  void Push(InputEvent&& e);
  void InstallMouse(bool on);
  void InstallKeyboard(bool on);
  void RefreshForeground();

  std::thread thread_;
  std::atomic<DWORD> tid_{0};
  Sink sink_;
  HANDLE ready_ = nullptr;
  HHOOK mouseHook_ = nullptr, kbdHook_ = nullptr;  // owned by the input thread
  std::atomic<bool> mouseOn_{false}, kbdOn_{false};

  std::mutex mu_;                 // guards policy_
  KeyPolicy policy_;

  // hook-thread-only state
  bool down_[256] = {};
  ForegroundInfo fg_;
  DWORD fgTick_ = 0;
  HWND fgWnd_ = nullptr;
};

}  // namespace pcs
