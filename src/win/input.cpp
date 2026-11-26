#include "input.hpp"

#include <iterator>
#include <utility>

#include "platform.hpp"

namespace pcs {

static InputThread* g_input = nullptr;
constexpr UINT kCmdMouse = WM_APP + 10, kCmdKeyboard = WM_APP + 11;

static LRESULT CALLBACK MouseProc(int code, WPARAM w, LPARAM l) {
  if (code == HC_ACTION && g_input) {
    try { g_input->OnMouse(w, *reinterpret_cast<const MSLLHOOKSTRUCT*>(l)); } catch (...) {}
  }
  return CallNextHookEx(nullptr, code, w, l);
}
static LRESULT CALLBACK KeyProc(int code, WPARAM w, LPARAM l) {
  if (code == HC_ACTION && g_input) {
    try { g_input->OnKey(w, *reinterpret_cast<const KBDLLHOOKSTRUCT*>(l)); } catch (...) {}
  }
  return CallNextHookEx(nullptr, code, w, l);
}

bool InputThread::Start(Sink sink) {
  if (thread_.joinable()) return true;
  sink_ = std::move(sink);
  g_input = this;
  ready_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
  thread_ = std::thread([this] { Run(); });
  DWORD r = WaitForSingleObject(ready_, 3000);
  CloseHandle(ready_);
  ready_ = nullptr;
  return r == WAIT_OBJECT_0 && tid_ != 0;
}

void InputThread::Stop() {
  if (!thread_.joinable()) return;
  PostThreadMessageW(tid_, WM_QUIT, 0, 0);
  thread_.join();
  tid_ = 0;
  g_input = nullptr;
}

void InputThread::SetMouseHook(bool on) { if (tid_) PostThreadMessageW(tid_, kCmdMouse, on ? 1 : 0, 0); }
void InputThread::SetKeyboardHook(bool on) { if (tid_) PostThreadMessageW(tid_, kCmdKeyboard, on ? 1 : 0, 0); }

void InputThread::SetPolicy(const KeyPolicy& p) {
  std::lock_guard<std::mutex> lk(mu_);
  policy_ = p;
}

void InputThread::Push(InputEvent&& e) {
  if (sink_) sink_(e);
}

void InputThread::InstallMouse(bool on) {
  if (on && !mouseHook_) {
    mouseHook_ = SetWindowsHookExW(WH_MOUSE_LL, MouseProc, GetModuleHandleW(nullptr), 0);
    if (!mouseHook_) plat::Log("mouse hook install failed (error %lu)", GetLastError());
  } else if (!on && mouseHook_) {
    UnhookWindowsHookEx(mouseHook_);
    mouseHook_ = nullptr;
  }
  mouseOn_ = mouseHook_ != nullptr;
}

void InputThread::InstallKeyboard(bool on) {
  if (on && !kbdHook_) {
    kbdHook_ = SetWindowsHookExW(WH_KEYBOARD_LL, KeyProc, GetModuleHandleW(nullptr), 0);
    if (!kbdHook_) plat::Log("keyboard hook install failed (error %lu)", GetLastError());
    std::fill(std::begin(down_), std::end(down_), false);
  } else if (!on && kbdHook_) {
    UnhookWindowsHookEx(kbdHook_);
    kbdHook_ = nullptr;
    std::fill(std::begin(down_), std::end(down_), false);
  }
  kbdOn_ = kbdHook_ != nullptr;
}

void InputThread::Run() {
  MSG m;
  PeekMessageW(&m, nullptr, WM_USER, WM_USER, PM_NOREMOVE);  // create the thread's message queue
  tid_ = GetCurrentThreadId();
  SetEvent(ready_);
  // Windows silently drops a hook whose callback was too slow once; refresh them once a minute.
  UINT_PTR timer = SetTimer(nullptr, 0, 60000, nullptr);
  while (GetMessageW(&m, nullptr, 0, 0) > 0) {
    if (m.message == kCmdMouse) InstallMouse(m.wParam != 0);
    else if (m.message == kCmdKeyboard) InstallKeyboard(m.wParam != 0);
    else if (m.message == WM_TIMER && m.hwnd == nullptr) {
      if (mouseHook_) { InstallMouse(false); InstallMouse(true); }
      if (kbdHook_) { InstallKeyboard(false); InstallKeyboard(true); }
    } else {
      TranslateMessage(&m);
      DispatchMessageW(&m);
    }
  }
  if (timer) KillTimer(nullptr, timer);
  InstallMouse(false);
  InstallKeyboard(false);
}

void InputThread::OnMouse(WPARAM msg, const MSLLHOOKSTRUCT& info) {
  InputEvent e;
  switch (msg) {
    case WM_LBUTTONDOWN: e.kind = InputEvent::MouseDown; e.button = Button::Left; break;
    case WM_LBUTTONUP: e.kind = InputEvent::MouseUp; e.button = Button::Left; break;
    case WM_RBUTTONDOWN: e.kind = InputEvent::MouseDown; e.button = Button::Right; break;
    case WM_RBUTTONUP: e.kind = InputEvent::MouseUp; e.button = Button::Right; break;
    case WM_MBUTTONDOWN: e.kind = InputEvent::MouseDown; e.button = Button::Middle; break;
    case WM_MBUTTONUP: e.kind = InputEvent::MouseUp; e.button = Button::Middle; break;
    default: return;
  }
  e.x = info.pt.x;
  e.y = info.pt.y;
  e.t = plat::NowSec();
  Push(std::move(e));
}

void InputThread::RefreshForeground() {
  DWORD now = GetTickCount();
  HWND fg = GetForegroundWindow();
  if (fg == fgWnd_ && now - fgTick_ < 300) return;
  fgWnd_ = fg;
  fgTick_ = now;
  fg_ = ForegroundInfo();
  if (!fg) { fg_.unknown = true; return; }
  DWORD pid = 0;
  DWORD tid = GetWindowThreadProcessId(fg, &pid);
  fg_.exeLower = plat::ProcessExeLower(pid);
  if (fg_.exeLower.empty()) { fg_.unknown = true; return; }  // cannot identify => treat as sensitive
  wchar_t title[256] = L"";
  GetWindowTextW(fg, title, 256);
  fg_.titleLower = plat::LowerUtf8(title);
  GUITHREADINFO gti = {};
  gti.cbSize = sizeof gti;
  HWND focus = fg;
  if (GetGUIThreadInfo(tid, &gti) && gti.hwndFocus) focus = gti.hwndFocus;
  wchar_t cls[64] = L"";
  GetClassNameW(focus, cls, 64);
  std::wstring c(cls);
  CharLowerBuffW(&c[0], static_cast<DWORD>(c.size()));
  if (c.find(L"edit") != std::wstring::npos) {
    LONG_PTR style = GetWindowLongPtrW(focus, GWL_STYLE);
    if (style & ES_PASSWORD) fg_.passwordFocus = true;
  }
}

void InputThread::OnKey(WPARAM msg, const KBDLLHOOKSTRUCT& info) {
  const unsigned vkc = info.vkCode & 0xFF;
  const bool isDown = msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN;
  const bool isUp = msg == WM_KEYUP || msg == WM_SYSKEYUP;
  if (!isDown && !isUp) return;
  // Track modifier state ourselves (accurate inside the hook).
  bool wasDown = down_[vkc];
  down_[vkc] = isDown;
  if (isUp || wasDown) return;                 // ignore key-up and auto-repeat
  if (info.flags & LLKHF_INJECTED) return;     // never display synthetic input (autotype, remote tools)

  KeyEvent ev;
  ev.vk = vkc;
  ev.ctrl = down_[VK_LCONTROL] || down_[VK_RCONTROL];
  ev.alt = down_[VK_LMENU] || down_[VK_RMENU];
  ev.shift = down_[VK_LSHIFT] || down_[VK_RSHIFT];
  ev.win = down_[VK_LWIN] || down_[VK_RWIN];
  ev.capsLock = (GetKeyState(VK_CAPITAL) & 1) != 0;
  if (IsModifierKey(vkc)) return;

  KeyPolicy pol;
  {
    std::lock_guard<std::mutex> lk(mu_);
    pol = policy_;
  }
  RefreshForeground();
  auto label = DescribeKey(ev, fg_, pol);
  if (!label) return;  // dropped here: sensitive keys never reach the queue
  InputEvent e;
  e.kind = InputEvent::Key;
  e.label = *label;
  e.t = plat::NowSec();
  Push(std::move(e));
}

}  // namespace pcs
