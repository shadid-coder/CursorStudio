#include "app.hpp"

#include <cmath>

#include "../core/hotkey.hpp"
#include "dashboard.hpp"
#include "effects.hpp"

namespace pcs {

namespace {
constexpr int kDrawHotkeyBase = 200;
constexpr UINT_PTR kSaveTimer = 77;
enum DrawKey { DK_Exit = 0, DK_Undo, DK_Clear, DK_Tool1, DK_Tool2, DK_Tool3, DK_Tool4, DK_Tool5, DK_Color, DK_Narrow, DK_Wide, DK_Count };
const uint32_t kPenColors[] = {0xFF453A, 0xFFD60A, 0x30D158, 0x0A84FF, 0xFFFFFF, 0x000000};
enum Cmd { CMD_OPEN = 1, CMD_EFFECTS, CMD_PRESENT, CMD_DRAW, CMD_SPOT, CMD_ZOOM, CMD_PANIC, CMD_RESETCOUNT, CMD_EXIT };
}  // namespace

App::App() {}
App::~App() {}

// ---------------------------------------------------------------- lifecycle
int App::Run(HINSTANCE inst, const std::wstring& cmdLine) {
  inst_ = inst;
  paths_ = plat::ResolvePaths();
  plat::LogOpen(paths_.logFile);
  plat::InstallCrashHandler(paths_.crashFile);
  plat::Log("start (portable=%d)", paths_.portable ? 1 : 0);
  const bool startMinimized = cmdLine.find(L"--minimized") != std::wstring::npos;

  presets_.reset(new PresetStore(paths_.presetsDir));
  LoadResult lr = LoadSettingsFile(paths_.settingsFile, s_);
  if (lr.status == LoadStatus::Corrupt) {
    loadNote = L"Your settings file was unreadable, so defaults were restored. The old file was kept as settings.json.corrupt.";
    plat::Log("settings corrupt: %s", lr.message.c_str());
  } else if (lr.status == LoadStatus::IoError) {
    loadNote = L"Settings could not be read; using defaults.";
    plat::Log("settings io error: %s", lr.message.c_str());
  } else if (lr.issues > 0) {
    plat::Log("settings had %d invalid values (ignored)", lr.issues);
  }
  if (paths_.portable) s_.startWithWindows = false;  // portable mode never touches the registry
  else s_.startWithWindows = plat::GetAutostart();
  autostartKnown_ = s_.startWithWindows;

  Gdiplus::GdiplusStartupInput gsi;
  if (Gdiplus::GdiplusStartup(&gdiToken_, &gsi, nullptr) != Gdiplus::Ok) {
    MessageBoxW(nullptr, L"Could not initialise the graphics subsystem (GDI+).", L"Private Cursor Studio", MB_ICONERROR);
    return 2;
  }
  timeBeginPeriod(1);

  int rc = 0;
  if (!CreateMainWindow()) {
    MessageBoxW(nullptr, L"Could not create the application window.", L"Private Cursor Studio", MB_ICONERROR);
    rc = 3;
  } else {
    // Application icon: embedded resource 101 (resources/app.ico). Falls back to a generated icon if missing.
    icon_ = static_cast<HICON>(LoadImageW(inst_, MAKEINTRESOURCEW(101), IMAGE_ICON, GetSystemMetrics(SM_CXICON),
                                          GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR));
    iconSmall_ = static_cast<HICON>(LoadImageW(inst_, MAKEINTRESOURCEW(101), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON),
                                               GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR));
    if (!icon_) {
      Gdiplus::Bitmap bmp(32, 32, PixelFormat32bppARGB);
      Gdiplus::Graphics g(&bmp);
      g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
      g.Clear(Gdiplus::Color(0, 0, 0, 0));
      Gdiplus::SolidBrush bg(Gdiplus::Color(255, 24, 26, 34));
      g.FillEllipse(&bg, 1, 1, 30, 30);
      Gdiplus::Pen ring(Gdiplus::Color(255, 255, 196, 0), 3.2f);
      g.DrawEllipse(&ring, 6.0f, 6.0f, 20.0f, 20.0f);
      Gdiplus::SolidBrush dot(Gdiplus::Color(255, 255, 255, 255));
      g.FillEllipse(&dot, 13.5f, 13.5f, 5.0f, 5.0f);
      bmp.GetHICON(&icon_);
    }
    dashboard_.reset(new Dashboard(*this));
    dashboard_->Create(inst_);
    AddTray();
    if (!engine_.Start(inst_)) {
      plat::Log("render engine failed to start");
      MessageBoxW(nullptr, L"Could not create the overlay windows. Effects are unavailable, but you can still use the dashboard.", L"Private Cursor Studio", MB_ICONERROR);
    }
    if (!input_.Start([this](const InputEvent& e) { engine_.PostInput(e); })) plat::Log("input thread failed to start");
    PushToEngine();
    RegisterHotkeys();
    UpdateHooks();
    SetTimer(msgWnd_, kSaveTimer, 400, nullptr);
    if (!loadNote.empty()) Toast(loadNote, 10.0);

    if (!s_.firstRunDone || (!startMinimized && !s_.startHidden)) dashboard_->Show();
    if (!s_.firstRunDone) { s_.firstRunDone = true; dirtySave_ = true; lastEdit_ = plat::NowSec(); }

    running_ = true;
    // The UI thread only handles messages now (tray, hotkeys, dashboard). All rendering lives on the engine thread.
    MSG m;
    while (running_ && GetMessageW(&m, nullptr, 0, 0) > 0) {
      TranslateMessage(&m);
      DispatchMessageW(&m);
    }
    running_ = false;
  }

  // ---- orderly shutdown: hooks first (privacy), then windows, then save ----
  plat::Log("shutting down");
  if (msgWnd_) KillTimer(msgWnd_, kSaveTimer);
  input_.Stop();
  engine_.Stop();
  UnregisterHotkeys();
  RegisterDrawHotkeys(false);
  RestoreFromPresentation();
  SaveNow();
  RemoveTray();
  dashboard_.reset();
  if (msgWnd_) { DestroyWindow(msgWnd_); msgWnd_ = nullptr; }
  if (iconSmall_ && iconSmall_ != icon_) DestroyIcon(iconSmall_);
  iconSmall_ = nullptr;
  if (icon_) { DestroyIcon(icon_); icon_ = nullptr; }
  Gdiplus::GdiplusShutdown(gdiToken_);
  timeEndPeriod(1);
  plat::Log("stopped");
  return rc;
}

bool App::CreateMainWindow() {
  WNDCLASSEXW wc = {};
  wc.cbSize = sizeof wc;
  wc.lpfnWndProc = &App::MainProc;
  wc.hInstance = inst_;
  wc.lpszClassName = L"PCS_Main";
  if (!RegisterClassExW(&wc)) return false;
  taskbarCreated_ = RegisterWindowMessageW(L"TaskbarCreated");
  // Hidden top-level window (not message-only) so it receives broadcasts such as TaskbarCreated.
  msgWnd_ = CreateWindowExW(WS_EX_TOOLWINDOW, L"PCS_Main", L"Private Cursor Studio (hidden)", WS_POPUP, 0, 0, 0, 0,
                            nullptr, nullptr, inst_, this);
  return msgWnd_ != nullptr;
}

LRESULT CALLBACK App::MainProc(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (m == WM_NCCREATE) {
    SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams));
  }
  App* self = reinterpret_cast<App*>(GetWindowLongPtrW(h, GWLP_USERDATA));
  if (self) return self->HandleMessage(h, m, w, l);
  return DefWindowProcW(h, m, w, l);
}

LRESULT App::HandleMessage(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (m == taskbarCreated_ && taskbarCreated_) { trayAdded_ = false; AddTray(); return 0; }
  if (m == plat::ShowExistingMessage()) { ShowDashboard(); return 0; }
  switch (m) {
    case WM_HOTKEY: OnHotkey(static_cast<int>(w)); return 0;
    case WM_PCS_QUIT: Quit(); return 0;
    case WM_TIMER:
      if (w == kSaveTimer && dirtySave_ && !presentation_ && plat::NowSec() - lastEdit_ > 0.6) SaveNow();
      return 0;
    case WM_PCS_TRAY: {
      UINT ev = LOWORD(l);
      if (ev == WM_LBUTTONUP || ev == WM_LBUTTONDBLCLK) ShowDashboard();
      else if (ev == WM_RBUTTONUP || ev == WM_CONTEXTMENU) ShowTrayMenu();
      return 0;
    }
    case WM_COMMAND:
      switch (LOWORD(w)) {
        case CMD_OPEN: ShowDashboard(); break;
        case CMD_EFFECTS: s_.masterEnabled = !s_.masterEnabled; OnSettingsEdited(); break;
        case CMD_PRESENT: TogglePresentation(); break;
        case CMD_DRAW: ToggleDraw(); break;
        case CMD_SPOT: s_.spEnabled = !s_.spEnabled; OnSettingsEdited(); break;
        case CMD_ZOOM: s_.zmEnabled = !s_.zmEnabled; OnSettingsEdited(); break;
        case CMD_PANIC: TogglePanic(); break;
        case CMD_RESETCOUNT: ResetCounter(); break;
        case CMD_EXIT: Quit(); break;
      }
      return 0;
    case WM_DISPLAYCHANGE: engine_.Post(Engine::Cmd::RebuildMonitors); return 0;
    case WM_QUERYENDSESSION: return TRUE;
    case WM_ENDSESSION:
      if (w) { input_.Stop(); engine_.Stop(); RestoreFromPresentation(); SaveNow(); }
      return 0;
    case WM_DESTROY: return 0;
  }
  return DefWindowProcW(h, m, w, l);
}

void App::Quit() {
  if (!running_) return;
  running_ = false;
  PostQuitMessage(0);
}

void App::ShowDashboard() {
  if (panic_) return;  // never pop UI while emergency-hidden
  if (dashboard_) dashboard_->Show();
}

// ---------------------------------------------------------------- tray
void App::AddTray() {
  if (trayAdded_) return;
  NOTIFYICONDATAW nid = {};
  nid.cbSize = sizeof nid;
  nid.hWnd = msgWnd_;
  nid.uID = 1;
  nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
  nid.uCallbackMessage = WM_PCS_TRAY;
  nid.hIcon = iconSmall();
  wcsncpy(nid.szTip, L"Private Cursor Studio", (sizeof nid.szTip / sizeof nid.szTip[0]) - 1);
  trayAdded_ = Shell_NotifyIconW(NIM_ADD, &nid) != FALSE;
  if (!trayAdded_) plat::Log("tray icon could not be added");
}
void App::RemoveTray() {
  if (!trayAdded_) return;
  NOTIFYICONDATAW nid = {};
  nid.cbSize = sizeof nid;
  nid.hWnd = msgWnd_;
  nid.uID = 1;
  Shell_NotifyIconW(NIM_DELETE, &nid);
  trayAdded_ = false;
}
void App::UpdateTrayTip() {
  if (!trayAdded_) return;
  NOTIFYICONDATAW nid = {};
  nid.cbSize = sizeof nid;
  nid.hWnd = msgWnd_;
  nid.uID = 1;
  nid.uFlags = NIF_TIP;
  const wchar_t* t = panic_ ? L"Private Cursor Studio - HIDDEN (emergency)" : !s_.masterEnabled ? L"Private Cursor Studio - effects off"
                     : presentation_ ? L"Private Cursor Studio - presentation mode" : L"Private Cursor Studio";
  wcsncpy(nid.szTip, t, (sizeof nid.szTip / sizeof nid.szTip[0]) - 1);
  Shell_NotifyIconW(NIM_MODIFY, &nid);
}
void App::ShowTrayMenu() {
  HMENU menu = CreatePopupMenu();
  auto add = [&](UINT id, const wchar_t* text, bool checked) {
    AppendMenuW(menu, MF_STRING | (checked ? MF_CHECKED : 0), id, text);
  };
  add(CMD_OPEN, L"Open dashboard", false);
  AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
  add(CMD_EFFECTS, L"Effects enabled", s_.masterEnabled);
  add(CMD_PRESENT, L"Presentation mode", presentation_);
  add(CMD_DRAW, L"Drawing mode", drawMode_);
  add(CMD_SPOT, L"Spotlight", s_.spEnabled);
  add(CMD_ZOOM, L"Zoom lens", s_.zmEnabled);
  add(CMD_RESETCOUNT, L"Reset click counter", false);
  AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
  add(CMD_PANIC, L"EMERGENCY HIDE", panic_);
  AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
  add(CMD_EXIT, L"Exit", false);
  POINT pt;
  GetCursorPos(&pt);
  SetForegroundWindow(msgWnd_);
  TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, pt.x, pt.y, 0, msgWnd_, nullptr);
  PostMessageW(msgWnd_, WM_NULL, 0, 0);
  DestroyMenu(menu);
}

// ---------------------------------------------------------------- hotkeys
void App::RegisterHotkeys() {
  UnregisterHotkeys();
  const auto& defs = HotkeyDefs();
  hkOk_.assign(defs.size(), false);
  for (size_t i = 0; i < defs.size(); ++i) {
    auto hk = ParseHotkey(s_.hotkeys.*(defs[i].member));
    if (!hk) continue;
    hkOk_[i] = RegisterHotKey(msgWnd_, static_cast<int>(i) + 1, hk->mods | MOD_NOREPEAT, hk->vk) != FALSE;
    if (!hkOk_[i]) plat::Log("hotkey %s (%s) could not be registered (in use by another app?)", defs[i].id,
                             (s_.hotkeys.*(defs[i].member)).c_str());
  }
}
void App::UnregisterHotkeys() {
  for (size_t i = 0; i < hkOk_.size(); ++i)
    if (hkOk_[i]) UnregisterHotKey(msgWnd_, static_cast<int>(i) + 1);
  hkOk_.assign(hkOk_.size(), false);
}

bool App::SetHotkey(size_t index, const std::string& text, std::string* err) {
  const auto& defs = HotkeyDefs();
  if (index >= defs.size()) return false;
  auto hk = ParseHotkey(text);
  if (!hk) { if (err) *err = "That combination is not supported (needs a modifier plus a key)."; return false; }
  std::string canon = FormatHotkey(*hk);
  for (size_t i = 0; i < defs.size(); ++i)
    if (i != index && ParseHotkey(s_.hotkeys.*(defs[i].member)) == hk) {
      if (err) *err = std::string("Already used by \"") + defs[i].label + "\".";
      return false;
    }
  s_.hotkeys.*(defs[index].member) = canon;
  RegisterHotkeys();
  if (!hkOk_[index] && err) *err = "Saved, but Windows or another app already owns that shortcut.";
  dirtySave_ = true;
  lastEdit_ = plat::NowSec();
  return hkOk_[index];
}

void App::RegisterDrawHotkeys(bool on) {
  if (on == drawHotkeysOn_) return;
  struct K { UINT mods; UINT vk; };
  const K keys[DK_Count] = {{0, VK_ESCAPE}, {MOD_CONTROL, 'Z'}, {0, VK_DELETE}, {0, '1'}, {0, '2'}, {0, '3'},
                            {0, '4'}, {0, '5'}, {0, 'C'}, {0, VK_OEM_4}, {0, VK_OEM_6}};
  for (int i = 0; i < DK_Count; ++i) {
    if (on) {
      if (!RegisterHotKey(msgWnd_, kDrawHotkeyBase + i, keys[i].mods | MOD_NOREPEAT, keys[i].vk))
        plat::Log("draw hotkey %d unavailable", i);
    } else UnregisterHotKey(msgWnd_, kDrawHotkeyBase + i);
  }
  drawHotkeysOn_ = on;
}

void App::OnHotkey(int id) {
  if (id >= kDrawHotkeyBase) {
    int k = id - kDrawHotkeyBase;
    switch (k) {
      case DK_Exit: SetDrawMode(false); break;
      case DK_Undo: UndoStroke(); break;
      case DK_Clear: ClearStrokes(); break;
      case DK_Tool1: case DK_Tool2: case DK_Tool3: case DK_Tool4: case DK_Tool5: s_.dwTool = k - DK_Tool1; dirtySave_ = true; break;
      case DK_Color: {
        size_t n = sizeof kPenColors / sizeof kPenColors[0], idx = 0;
        for (size_t i = 0; i < n; ++i) if (kPenColors[i] == s_.dwColor) idx = i + 1;
        s_.dwColor = kPenColors[idx % n];
        dirtySave_ = true;
        break;
      }
      case DK_Narrow: (s_.dwTool == 1 ? s_.dwHlWidth : s_.dwWidth) = (std::max)(1.0, (s_.dwTool == 1 ? s_.dwHlWidth : s_.dwWidth) - 1.0); dirtySave_ = true; break;
      case DK_Wide: (s_.dwTool == 1 ? s_.dwHlWidth : s_.dwWidth) = (std::min)(s_.dwTool == 1 ? 80.0 : 40.0, (s_.dwTool == 1 ? s_.dwHlWidth : s_.dwWidth) + 1.0); dirtySave_ = true; break;
    }
    lastEdit_ = plat::NowSec();
    PushToEngine();
    return;
  }
  const auto& defs = HotkeyDefs();
  if (id < 1 || static_cast<size_t>(id) > defs.size()) return;
  std::string which = defs[static_cast<size_t>(id) - 1].id;
  if (which == "quitApp") { Quit(); return; }
  if (which == "emergencyHide") { TogglePanic(); return; }
  if (panic_) { return; }  // everything else is inert while hidden
  if (which == "toggleEffects") { s_.masterEnabled = !s_.masterEnabled; OnSettingsEdited(); }
  else if (which == "toggleSpotlight") { s_.spEnabled = !s_.spEnabled; OnSettingsEdited(); }
  else if (which == "toggleZoom") { s_.zmEnabled = !s_.zmEnabled; OnSettingsEdited(); }
  else if (which == "zoomIn") { s_.zmFactor = Clamp(s_.zmFactor * 1.25, 1.25, 8.0); OnSettingsEdited(); }
  else if (which == "zoomOut") { s_.zmFactor = Clamp(s_.zmFactor / 1.25, 1.25, 8.0); OnSettingsEdited(); }
  else if (which == "toggleDraw") ToggleDraw();
  else if (which == "clearDrawing") ClearStrokes();
  else if (which == "togglePresentation") TogglePresentation();
  else if (which == "toggleKeys") { s_.kvEnabled = !s_.kvEnabled; OnSettingsEdited(); }
  else if (which == "resetCounter") ResetCounter();
  else if (which == "showDashboard") ShowDashboard();
}

// ---------------------------------------------------------------- overlays / hooks
void App::PushToEngine() {
  engine_.SetSettings(s_);
  engine_.SetState(s_.masterEnabled, panic_, drawMode_);
}

void App::UpdateHooks() {
  const bool master = Master();
  const bool needMouse = master && !drawMode_ && (s_.rpEnabled || s_.ctEnabled || (s_.hlEnabled && s_.rpHoldRing));
  const bool needKbd = master && !drawMode_ && s_.kvEnabled;
  KeyPolicy pol;
  pol.mode = static_cast<KeyMode>(s_.kvMode);
  pol.pauseInBrowsers = s_.kvPauseInBrowsers;
  pol.sensitiveTitles = s_.kvSensitiveTitles;
  for (auto& a : s_.kvExcludedApps) pol.excludedApps.push_back(ToLowerAscii(a));
  input_.SetPolicy(pol);
  input_.SetMouseHook(needMouse);
  input_.SetKeyboardHook(needKbd);
  if (!needKbd) engine_.Post(Engine::Cmd::ClearTransient);
}

void App::OnSettingsEdited() {
  if (!paths_.portable && s_.startWithWindows != autostartKnown_) {
    if (plat::SetAutostart(s_.startWithWindows, paths_.exePath.wstring())) autostartKnown_ = s_.startWithWindows;
    else { s_.startWithWindows = autostartKnown_; Toast(L"Could not change the Windows startup entry."); }
  }
  if (paths_.portable) s_.startWithWindows = false;
  UpdateHooks();
  if (!Master() && drawMode_) SetDrawMode(false);
  UpdateTrayTip();
  if (dashboard_) dashboard_->ApplyWindowSettings();
  dirtySave_ = true;
  lastEdit_ = plat::NowSec();
  PushToEngine();
}

void App::SetDrawMode(bool on) {
  if (on == drawMode_) return;
  if (on && !Master()) return;
  drawMode_ = on;
  RegisterDrawHotkeys(on);
  UpdateHooks();
  PushToEngine();
  Toast(on ? L"Drawing mode ON - press Esc to exit" : L"Drawing mode off", 2.5);
}
void App::ToggleDraw() { SetDrawMode(!drawMode_); }

// ---------------------------------------------------------------- toggles
void App::TogglePanic() {
  panic_ = !panic_;
  if (panic_) {
    if (drawMode_) SetDrawMode(false);
    if (dashboard_) dashboard_->Hide();
    UpdateHooks();  // removes every hook
    PushToEngine();  // the engine hides every overlay window and drops transient state
    plat::Log("emergency hide ON");
  } else {
    UpdateHooks();
    PushToEngine();
    plat::Log("emergency hide OFF");
    Toast(L"Emergency hide off - overlays restored", 3.0);
  }
  UpdateTrayTip();
}

void App::TogglePresentation() {
  if (!presentation_) {
    presBackup_ = s_;
    presentation_ = true;
    presets_->Load("Presentation", s_);
    s_.masterEnabled = true;
    if (dashboard_) dashboard_->Hide();
    Toast(L"Presentation mode ON", 2.5);
  } else {
    RestoreFromPresentation();
    Toast(L"Presentation mode off - previous settings restored", 3.0);
  }
  OnSettingsEdited();
  dirtySave_ = !presentation_;
}

void App::RestoreFromPresentation() {
  if (!presentation_) return;
  ApplyLook(s_, presBackup_);
  s_.masterEnabled = presBackup_.masterEnabled;  // presentation mode forces effects on; put the switch back
  presentation_ = false;
}

void App::ResetCounter() { engine_.Post(Engine::Cmd::ResetCounter); }
void App::UndoStroke() { engine_.Post(Engine::Cmd::UndoStroke); }
void App::ClearStrokes() { engine_.Post(Engine::Cmd::ClearStrokes); }

void App::ApplyPreset(const std::string& name) {
  if (presets_->Load(name, s_)) {
    s_.activePreset = name;
    OnSettingsEdited();
    Toast(L"Preset applied: " + plat::Widen(name), 2.5);
  } else Toast(L"Could not load that preset.");
}
bool App::SaveUserPreset(const std::string& name, std::string* err) {
  if (!presets_->SaveUser(name, s_, err)) return false;
  s_.activePreset = SanitizePresetName(name);
  dirtySave_ = true;
  lastEdit_ = plat::NowSec();
  return true;
}
bool App::DeleteUserPreset(const std::string& name) { return presets_->DeleteUser(name); }
std::vector<std::string> App::AllPresetNames() {
  std::vector<std::string> v = BuiltinPresetNames();
  for (auto& n : presets_->UserPresetNames()) v.push_back(n);
  return v;
}

void App::ResetAllSettings() {
  bool portable = paths_.portable;
  Settings fresh;
  fresh.firstRunDone = true;
  s_ = fresh;
  if (!portable) s_.startWithWindows = autostartKnown_;
  presentation_ = false;
  RegisterHotkeys();
  OnSettingsEdited();
  Toast(L"All settings reset to defaults", 3.0);
}

void App::ExcludeApp(const std::string& exe) {
  if (exe.empty()) return;
  for (auto& a : s_.kvExcludedApps) if (ToLowerAscii(a) == exe) return;
  if (s_.kvExcludedApps.size() < 64) s_.kvExcludedApps.push_back(exe);
  OnSettingsEdited();
}

void App::Toast(const std::wstring& t, double sec) { toast_ = t; toastUntil_ = plat::NowSec() + sec; if (dashboard_) dashboard_->Invalidate(); }
std::wstring App::ToastText() const { return plat::NowSec() < toastUntil_ ? toast_ : std::wstring(); }

void App::SaveNow() {
  std::string err;
  if (!SaveSettingsFile(paths_.settingsFile, s_, &err)) {
    plat::Log("settings save failed: %s", err.c_str());
    Toast(L"Could not save settings: " + plat::Widen(err), 8.0);
  } else dirtySave_ = false;
}

}  // namespace pcs
