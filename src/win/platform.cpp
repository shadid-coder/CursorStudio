#include "platform.hpp"

#include <cstdarg>
#include <cstdio>
#include <cwchar>
#include <mutex>

namespace pcs::plat {

std::wstring Widen(const std::string& s) {
  if (s.empty()) return L"";
  int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
  if (n <= 0) return L"";
  std::wstring w(static_cast<size_t>(n), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), &w[0], n);
  return w;
}
std::string Narrow(const std::wstring& w) {
  if (w.empty()) return "";
  int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
  if (n <= 0) return "";
  std::string s(static_cast<size_t>(n), '\0');
  WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), &s[0], n, nullptr, nullptr);
  return s;
}

double NowSec() {
  static LARGE_INTEGER freq = [] { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return f; }();
  LARGE_INTEGER c;
  QueryPerformanceCounter(&c);
  return static_cast<double>(c.QuadPart) / static_cast<double>(freq.QuadPart);
}

static bool EnsureWritableDir(const fs::path& p) {
  std::error_code ec;
  fs::create_directories(p, ec);
  fs::path probe = p / ".write_test";
  HANDLE h = CreateFileW(probe.wstring().c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                         FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
  if (h == INVALID_HANDLE_VALUE) return false;
  CloseHandle(h);
  return true;
}

Paths ResolvePaths() {
  Paths p;
  wchar_t buf[MAX_PATH * 2];
  DWORD n = GetModuleFileNameW(nullptr, buf, static_cast<DWORD>(sizeof buf / sizeof buf[0]));
  p.exePath = fs::path(std::wstring(buf, n));
  p.exeDir = p.exePath.parent_path();
  std::error_code ec;
  p.portable = fs::exists(p.exeDir / L"portable.flag", ec);
  fs::path data;
  if (p.portable) {
    data = p.exeDir / L"data";
  } else {
    wchar_t app[MAX_PATH];
    DWORD m = GetEnvironmentVariableW(L"APPDATA", app, MAX_PATH);
    data = (m > 0 && m < MAX_PATH) ? fs::path(app) / L"PrivateCursorStudio" : p.exeDir / L"data";
  }
  if (!EnsureWritableDir(data)) {
    // Last resort (e.g. portable folder on a read-only drive): temp folder, so the app still runs.
    wchar_t tmp[MAX_PATH];
    DWORD t = GetTempPathW(MAX_PATH, tmp);
    data = fs::path(std::wstring(tmp, t)) / L"PrivateCursorStudio";
    EnsureWritableDir(data);
  }
  p.dataDir = data;
  p.settingsFile = data / L"settings.json";
  p.presetsDir = data / L"presets";
  p.logFile = data / L"app.log";
  p.crashFile = data / L"crash.log";
  return p;
}

// ---- logging ----
static std::mutex g_logMu;
static fs::path g_logFile;

void LogOpen(const fs::path& file) {
  std::lock_guard<std::mutex> lk(g_logMu);
  g_logFile = file;
  std::error_code ec;
  if (fs::exists(file, ec) && fs::file_size(file, ec) > 256 * 1024) {
    fs::path old = file;
    old += L".1";
    fs::remove(old, ec);
    fs::rename(file, old, ec);
  }
}

void Log(const char* fmt, ...) {
  char msg[512];
  va_list ap;
  va_start(ap, fmt);
  std::vsnprintf(msg, sizeof msg, fmt, ap);
  va_end(ap);
  std::lock_guard<std::mutex> lk(g_logMu);
  if (g_logFile.empty()) return;
  FILE* f = _wfopen(g_logFile.wstring().c_str(), L"ab");
  if (!f) return;
  SYSTEMTIME t;
  GetLocalTime(&t);
  std::fprintf(f, "%04d-%02d-%02d %02d:%02d:%02d %s\r\n", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute,
               t.wSecond, msg);
  std::fclose(f);
}

// ---- single instance ----
static HANDLE g_mutex = nullptr;
UINT ShowExistingMessage() {
  static UINT m = RegisterWindowMessageW(L"PrivateCursorStudio.ShowDashboard");
  return m;
}
bool AcquireSingleInstance() {
  g_mutex = CreateMutexW(nullptr, TRUE, L"Local\\PrivateCursorStudio.SingleInstance.v1");
  if (g_mutex && GetLastError() == ERROR_ALREADY_EXISTS) {
    PostMessageW(HWND_BROADCAST, ShowExistingMessage(), 0, 0);
    return false;
  }
  return true;
}

// ---- autostart (HKCU Run key; only touched when the user flips the switch) ----
static const wchar_t* kRunKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const wchar_t* kRunValue = L"PrivateCursorStudio";

bool GetAutostart() {
  HKEY k;
  if (RegOpenKeyExW(HKEY_CURRENT_USER, kRunKey, 0, KEY_QUERY_VALUE, &k) != ERROR_SUCCESS) return false;
  bool has = RegQueryValueExW(k, kRunValue, nullptr, nullptr, nullptr, nullptr) == ERROR_SUCCESS;
  RegCloseKey(k);
  return has;
}
bool SetAutostart(bool on, const std::wstring& exePath) {
  HKEY k;
  if (RegCreateKeyExW(HKEY_CURRENT_USER, kRunKey, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr) != ERROR_SUCCESS)
    return false;
  LONG r;
  if (on) {
    std::wstring cmd = L"\"" + exePath + L"\" --minimized";
    r = RegSetValueExW(k, kRunValue, 0, REG_SZ, reinterpret_cast<const BYTE*>(cmd.c_str()),
                       static_cast<DWORD>((cmd.size() + 1) * sizeof(wchar_t)));
  } else {
    r = RegDeleteValueW(k, kRunValue);
    if (r == ERROR_FILE_NOT_FOUND) r = ERROR_SUCCESS;
  }
  RegCloseKey(k);
  return r == ERROR_SUCCESS;
}

// ---- process helpers ----
std::string LowerUtf8(const wchar_t* text) {
  std::wstring w(text ? text : L"");
  if (!w.empty()) CharLowerBuffW(&w[0], static_cast<DWORD>(w.size()));
  return Narrow(w);
}

std::string ProcessExeLower(DWORD pid) {
  HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
  if (!h) return "";
  wchar_t buf[MAX_PATH * 2];
  DWORD n = static_cast<DWORD>(sizeof buf / sizeof buf[0]);
  std::string out;
  if (QueryFullProcessImageNameW(h, 0, buf, &n)) {
    std::wstring full(buf, n);
    size_t slash = full.find_last_of(L"\\/");
    out = LowerUtf8(full.substr(slash == std::wstring::npos ? 0 : slash + 1).c_str());
  }
  CloseHandle(h);
  return out;
}

// ---- crash handler ----
static wchar_t g_crashPath[MAX_PATH * 2];
static LONG WINAPI CrashFilter(EXCEPTION_POINTERS* ep) {
  FILE* f = _wfopen(g_crashPath, L"ab");
  if (f) {
    SYSTEMTIME t;
    GetLocalTime(&t);
    std::fprintf(f, "%04d-%02d-%02d %02d:%02d:%02d unhandled exception 0x%08lX at %p\r\n", t.wYear, t.wMonth,
                 t.wDay, t.wHour, t.wMinute, t.wSecond, static_cast<unsigned long>(ep->ExceptionRecord->ExceptionCode),
                 ep->ExceptionRecord->ExceptionAddress);
    std::fclose(f);
  }
  return EXCEPTION_EXECUTE_HANDLER;  // terminate; Windows removes our hooks and overlay windows with the process
}
void InstallCrashHandler(const fs::path& crashFile) {
  std::wstring s = crashFile.wstring();
  wcsncpy(g_crashPath, s.c_str(), (sizeof g_crashPath / sizeof g_crashPath[0]) - 1);
  SetUnhandledExceptionFilter(CrashFilter);
}

}  // namespace pcs::plat
