// Stub of <windowsx.h> for the type-check harness.
#pragma once
#include "winstub.hpp"
#define GET_X_LPARAM(lp) ((int)(short)LOWORD(lp))
#define GET_Y_LPARAM(lp) ((int)(short)HIWORD(lp))
