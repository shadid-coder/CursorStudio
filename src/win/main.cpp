// Private Cursor Studio - entry point.
#include "app.hpp"
#include "platform.hpp"
#include "selftest.hpp"

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR cmdLine, int) {
  if (cmdLine && std::wstring(cmdLine).find(L"--selftest") != std::wstring::npos) return pcs::RunSelfTest(inst);
  if (cmdLine && std::wstring(cmdLine).find(L"--quit") != std::wstring::npos) {
    // Ask a running instance to exit cleanly (works even when the tray icon is hidden or the dashboard is closed).
    HWND other = FindWindowW(L"PCS_Main", nullptr);
    if (other) PostMessageW(other, WM_PCS_QUIT, 0, 0);
    return 0;
  }
  if (!pcs::plat::AcquireSingleInstance()) return 0;  // another instance is running and was asked to show itself
  int rc = 1;
  try {
    pcs::App app;
    rc = app.Run(inst, cmdLine ? cmdLine : L"");
  } catch (const std::exception& e) {
    pcs::plat::Log("fatal: %s", e.what());
    MessageBoxW(nullptr, L"Private Cursor Studio hit an unexpected error and will close.\nAll hooks and overlays are removed on exit.",
                L"Private Cursor Studio", MB_ICONERROR);
  } catch (...) {
    pcs::plat::Log("fatal: unknown exception");
  }
  return rc;
}
