// `PrivateCursorStudio.exe --selftest`: headless smoke test of the real Windows code paths.
// Writes a PASS/FAIL report to %TEMP%\pcs_selftest.txt and returns 0 only if every check passes.
#pragma once
#include "winheaders.hpp"

namespace pcs {
int RunSelfTest(HINSTANCE inst);
}
