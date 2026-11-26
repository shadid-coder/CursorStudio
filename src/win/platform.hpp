// Windows platform services: paths, logging, single instance, autostart, crash handler.
#pragma once
#include <filesystem>
#include <string>

#include "winheaders.hpp"

namespace pcs::plat {
namespace fs = std::filesystem;

std::wstring Widen(const std::string& s);
std::string Narrow(const std::wstring& s);
double NowSec();  // monotonic seconds (QueryPerformanceCounter)

struct Paths {
  fs::path exePath, exeDir, dataDir, settingsFile, presetsDir, logFile, crashFile;
  bool portable = false;
};
// Portable mode = a file named "portable.flag" next to the exe. Data then lives in <exe>\data and
// nothing is written to the registry or %APPDATA%. Otherwise data lives in %APPDATA%\PrivateCursorStudio.
Paths ResolvePaths();

void LogOpen(const fs::path& file);
void Log(const char* fmt, ...);  // application events/errors only; NEVER input content

// Returns false if another instance already runs (and asks it to show its dashboard).
bool AcquireSingleInstance();
UINT ShowExistingMessage();

bool GetAutostart();
bool SetAutostart(bool on, const std::wstring& exePath);

std::string ProcessExeLower(DWORD pid);  // file name only, lower-case, "" on failure
std::string LowerUtf8(const wchar_t* text);

// Writes only exception code + address + time to crash.log (no memory contents, no input data).
void InstallCrashHandler(const fs::path& crashFile);
}  // namespace pcs::plat
