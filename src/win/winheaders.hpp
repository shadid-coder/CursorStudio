// Single place that configures and includes the Windows headers.
#pragma once
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#ifdef PCS_WINSTUB
// Type-check harness only (tools/winstub): declarations of the Win32/GDI+ subset the app uses, so the Windows layer
// can be syntax-checked on a machine without the Windows SDK. Never defined in real builds.
#include "winstub.hpp"
#else
#include <algorithm>
#include <windows.h>
#include <mmsystem.h>
#include <objidl.h>
// GDI+ headers need the min/max macros that windows.h provides; make std versions visible to them.
namespace Gdiplus { using std::max; using std::min; }
#include <gdiplus.h>
#include <commdlg.h>
#include <shellapi.h>
#endif

// Private window messages (all handled by the hidden main window).
constexpr UINT WM_PCS_TRAY = WM_APP + 1;
constexpr UINT WM_PCS_INPUT = WM_APP + 2;
constexpr UINT WM_PCS_COLORPICK = WM_APP + 3;
constexpr UINT WM_PCS_ACTION = WM_APP + 4;  // deferred dashboard actions (never run inside WM_PAINT)
constexpr UINT WM_PCS_QUIT = WM_APP + 5;    // "--quit" from a second process, or any request to exit cleanly

#ifndef WDA_EXCLUDEFROMCAPTURE
#define WDA_EXCLUDEFROMCAPTURE 0x00000011
#endif
