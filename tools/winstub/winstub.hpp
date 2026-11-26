// Declarations-only stand-in for the Windows SDK subset used by Private Cursor Studio.
// PURPOSE: let `g++ -fsyntax-only -DPCS_WINSTUB -Itools/winstub` type-check src/win on any OS. It verifies the
// app's own interfaces (names, signatures, overloads, const-correctness) - NOT that the real SDK accepts the calls.
// Signatures follow the Windows SDK / GDI+ headers (including both INT and REAL drawing overloads).
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cwchar>

#define CALLBACK
#define WINAPI
#define WINAPI_
#define APIENTRY
#define TRUE 1
#define FALSE 0
#define MAX_PATH 260
#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)
#define HWND_BROADCAST ((HWND)0xffff)
#define HWND_TOPMOST ((HWND)(intptr_t)-1)
#define CW_USEDEFAULT ((int)0x80000000)
#define LOWORD(l) ((WORD)((uintptr_t)(l) & 0xffff))
#define HIWORD(l) ((WORD)(((uintptr_t)(l) >> 16) & 0xffff))
#define RGB(r, g, b) ((COLORREF)(((BYTE)(r) | ((WORD)((BYTE)(g)) << 8)) | (((DWORD)(BYTE)(b)) << 16)))
#define GetRValue(rgb) ((BYTE)(rgb))
#define GetGValue(rgb) ((BYTE)(((WORD)(rgb)) >> 8))
#define GetBValue(rgb) ((BYTE)((rgb) >> 16))
#define GET_WHEEL_DELTA_WPARAM(wp) ((short)HIWORD(wp))
#define WHEEL_DELTA 120

typedef int BOOL; typedef unsigned char BYTE; typedef unsigned short WORD; typedef unsigned int DWORD;
typedef int INT; typedef unsigned int UINT; typedef int LONG; typedef unsigned int ULONG;
typedef uintptr_t UINT_PTR; typedef intptr_t LONG_PTR; typedef uintptr_t ULONG_PTR; typedef uintptr_t WPARAM; typedef intptr_t LPARAM;
typedef intptr_t LRESULT; typedef void* HANDLE; typedef HANDLE HWND; typedef HANDLE HINSTANCE; typedef HANDLE HDC; typedef HANDLE HBITMAP;
typedef HANDLE HGDIOBJ; typedef HANDLE HICON; typedef HANDLE HMENU; typedef HANDLE HHOOK; typedef HANDLE HMONITOR; typedef HANDLE HCURSOR;
typedef HANDLE HKEY; typedef HANDLE HBRUSH; typedef HANDLE HMODULE; typedef DWORD COLORREF; typedef wchar_t WCHAR; typedef WCHAR* PWSTR;
typedef const WCHAR* LPCWSTR; typedef WCHAR* LPWSTR; typedef long LSTATUS; typedef void* LPVOID; typedef const void* LPCVOID; typedef BYTE* LPBYTE;
typedef HANDLE HDWP; typedef void* FARPROC_; typedef DWORD* LPDWORD; typedef unsigned long long ULONGLONG; typedef long long LONGLONG;

struct POINT { LONG x, y; };
struct SIZE { LONG cx, cy; };
struct RECT { LONG left, top, right, bottom; };
typedef RECT* LPRECT; typedef const RECT* LPCRECT;
struct MSG { HWND hwnd; UINT message; WPARAM wParam; LPARAM lParam; DWORD time; POINT pt; };
typedef LRESULT(CALLBACK* WNDPROC)(HWND, UINT, WPARAM, LPARAM);
struct WNDCLASSEXW { UINT cbSize; UINT style; WNDPROC lpfnWndProc; int cbClsExtra; int cbWndExtra; HINSTANCE hInstance; HICON hIcon; HCURSOR hCursor; HBRUSH hbrBackground; LPCWSTR lpszMenuName; LPCWSTR lpszClassName; HICON hIconSm; };
struct CREATESTRUCTW { LPVOID lpCreateParams; HINSTANCE hInstance; HMENU hMenu; HWND hwndParent; int cy, cx, y, x; LONG style; LPCWSTR lpszName; LPCWSTR lpszClass; DWORD dwExStyle; };
struct PAINTSTRUCT { HDC hdc; BOOL fErase; RECT rcPaint; BOOL fRestore; BOOL fIncUpdate; BYTE rgbReserved[32]; };
struct BITMAPINFOHEADER { DWORD biSize; LONG biWidth; LONG biHeight; WORD biPlanes; WORD biBitCount; DWORD biCompression; DWORD biSizeImage; LONG biXPelsPerMeter, biYPelsPerMeter; DWORD biClrUsed, biClrImportant; };
struct RGBQUAD { BYTE b, g, r, reserved; };
struct BITMAPINFO { BITMAPINFOHEADER bmiHeader; RGBQUAD bmiColors[1]; };
struct BLENDFUNCTION { BYTE BlendOp, BlendFlags, SourceConstantAlpha, AlphaFormat; };
struct UPDATELAYEREDWINDOWINFO { DWORD cbSize; HDC hdcDst; const POINT* pptDst; const SIZE* psize; HDC hdcSrc; const POINT* pptSrc; COLORREF crKey; const BLENDFUNCTION* pblend; DWORD dwFlags; const RECT* prcDirty; };
struct MSLLHOOKSTRUCT { POINT pt; DWORD mouseData; DWORD flags; DWORD time; ULONG_PTR dwExtraInfo; };
struct KBDLLHOOKSTRUCT { DWORD vkCode; DWORD scanCode; DWORD flags; DWORD time; ULONG_PTR dwExtraInfo; };
struct GUITHREADINFO { DWORD cbSize; DWORD flags; HWND hwndActive, hwndFocus, hwndCapture, hwndMenuOwner, hwndMoveSize, hwndCaret; RECT rcCaret; };
struct NOTIFYICONDATAW { DWORD cbSize; HWND hWnd; UINT uID; UINT uFlags; UINT uCallbackMessage; HICON hIcon; WCHAR szTip[128]; };
struct MINMAXINFO { POINT ptReserved, ptMaxSize, ptMaxPosition, ptMinTrackSize, ptMaxTrackSize; };
struct TRACKMOUSEEVENT { DWORD cbSize; DWORD dwFlags; HWND hwndTrack; DWORD dwHoverTime; };
struct MONITORINFO { DWORD cbSize; RECT rcMonitor; RECT rcWork; DWORD dwFlags; };
struct CHOOSECOLORW { DWORD lStructSize; HWND hwndOwner; HWND hInstance; COLORREF rgbResult; COLORREF* lpCustColors; DWORD Flags; LPARAM lCustData; void* lpfnHook; LPCWSTR lpTemplateName; };
union LARGE_INTEGER { struct { DWORD LowPart; LONG HighPart; }; LONGLONG QuadPart; };
struct SYSTEMTIME { WORD wYear, wMonth, wDayOfWeek, wDay, wHour, wMinute, wSecond, wMilliseconds; };
struct EXCEPTION_RECORD { DWORD ExceptionCode; DWORD ExceptionFlags; EXCEPTION_RECORD* ExceptionRecord; void* ExceptionAddress; };
struct EXCEPTION_POINTERS { EXCEPTION_RECORD* ExceptionRecord; void* ContextRecord; };
typedef LONG(WINAPI* LPTOP_LEVEL_EXCEPTION_FILTER)(EXCEPTION_POINTERS*);
typedef LRESULT(CALLBACK* HOOKPROC)(int, WPARAM, LPARAM);
typedef BOOL(CALLBACK* MONITORENUMPROC)(HMONITOR, HDC, LPRECT, LPARAM);
typedef struct { DWORD nLength; LPVOID lpSecurityDescriptor; BOOL bInheritHandle; } SECURITY_ATTRIBUTES;

// ---- constants ----
constexpr UINT WM_NULL = 0;
constexpr UINT WM_CREATE = 1;
constexpr UINT WM_DESTROY = 2;
constexpr UINT WM_SIZE = 5;
constexpr UINT WM_SETFOCUS = 7;
constexpr UINT WM_PAINT = 0x0F;
constexpr UINT WM_CLOSE = 0x10;
constexpr UINT WM_QUERYENDSESSION = 0x11;
constexpr UINT WM_ENDSESSION = 0x16;
constexpr UINT WM_ERASEBKGND = 0x14;
constexpr UINT WM_SETCURSOR = 0x20;
constexpr UINT WM_MOUSEACTIVATE = 0x21;
constexpr UINT WM_GETMINMAXINFO = 0x24;
constexpr UINT WM_NCCREATE = 0x81;
constexpr UINT WM_KEYDOWN = 0x100;
constexpr UINT WM_KEYUP = 0x101;
constexpr UINT WM_CHAR = 0x102;
constexpr UINT WM_SYSKEYDOWN = 0x104;
constexpr UINT WM_SYSKEYUP = 0x105;
constexpr UINT WM_COMMAND = 0x111;
constexpr UINT WM_TIMER = 0x113;
constexpr UINT WM_MOUSEMOVE = 0x200;
constexpr UINT WM_LBUTTONDOWN = 0x201;
constexpr UINT WM_LBUTTONUP = 0x202;
constexpr UINT WM_LBUTTONDBLCLK = 0x203;
constexpr UINT WM_RBUTTONDOWN = 0x204;
constexpr UINT WM_RBUTTONUP = 0x205;
constexpr UINT WM_MBUTTONDOWN = 0x207;
constexpr UINT WM_MBUTTONUP = 0x208;
constexpr UINT WM_MOUSEWHEEL = 0x20A;
constexpr UINT WM_MOUSELEAVE = 0x2A3;
constexpr UINT WM_DPICHANGED = 0x2E0;
constexpr UINT WM_CONTEXTMENU = 0x7B;
constexpr UINT WM_DISPLAYCHANGE = 0x7E;
constexpr UINT WM_HOTKEY = 0x312;
constexpr UINT WM_QUIT = 0x12;
constexpr UINT WM_USER = 0x400;
constexpr UINT WM_APP = 0x8000;

constexpr DWORD WS_POPUP = 0x80000000;
constexpr DWORD WS_OVERLAPPEDWINDOW = 0x00CF0000;
constexpr DWORD WS_CLIPCHILDREN = 0x02000000;
constexpr DWORD WS_EX_TOPMOST = 8;
constexpr DWORD WS_EX_TRANSPARENT = 0x20;
constexpr DWORD WS_EX_TOOLWINDOW = 0x80;
constexpr DWORD WS_EX_LAYERED = 0x80000;
constexpr DWORD WS_EX_NOACTIVATE = 0x08000000;
constexpr DWORD SWP_NOSIZE = 1;
constexpr DWORD SWP_NOMOVE = 2;
constexpr DWORD SWP_NOZORDER = 4;
constexpr DWORD SWP_NOACTIVATE = 0x10;
constexpr DWORD SWP_FRAMECHANGED = 0x20;
constexpr DWORD SWP_SHOWWINDOW = 0x40;
constexpr DWORD SWP_HIDEWINDOW = 0x80;
constexpr DWORD LWA_ALPHA = 2;
constexpr int THREAD_PRIORITY_ABOVE_NORMAL = 1;
constexpr DWORD MB_YESNOCANCEL = 3;
constexpr DWORD IDNO = 7;
constexpr DWORD SW_HIDE = 0;
constexpr DWORD SW_SHOWNORMAL = 1;
constexpr DWORD SW_SHOW = 5;
constexpr DWORD SW_RESTORE = 9;
constexpr DWORD SW_SHOWNOACTIVATE = 4;
constexpr DWORD MK_LBUTTON = 1;
constexpr DWORD MK_RBUTTON = 2;
constexpr DWORD MK_MBUTTON = 0x10;
constexpr DWORD MA_NOACTIVATE = 3;
constexpr DWORD ULW_ALPHA = 2;
constexpr DWORD AC_SRC_OVER = 0;
constexpr DWORD AC_SRC_ALPHA = 1;
constexpr DWORD BI_RGB = 0;
constexpr DWORD DIB_RGB_COLORS = 0;
constexpr DWORD SRCCOPY = 0x00CC0020;
constexpr DWORD HC_ACTION = 0;
constexpr DWORD WH_KEYBOARD_LL = 13;
constexpr DWORD WH_MOUSE_LL = 14;
constexpr DWORD LLKHF_INJECTED = 0x10;
constexpr DWORD MOD_ALT = 1;
constexpr DWORD MOD_CONTROL = 2;
constexpr DWORD MOD_SHIFT = 4;
constexpr DWORD MOD_WIN = 8;
constexpr DWORD MOD_NOREPEAT = 0x4000;
constexpr DWORD PROCESS_QUERY_LIMITED_INFORMATION = 0x1000;
constexpr DWORD WAIT_OBJECT_0 = 0;
constexpr DWORD QS_ALLINPUT = 0x4FF;
constexpr DWORD PM_NOREMOVE = 0;
constexpr DWORD PM_REMOVE = 1;
constexpr DWORD NIF_MESSAGE = 1;
constexpr DWORD NIF_ICON = 2;
constexpr DWORD NIF_TIP = 4;
constexpr DWORD NIM_ADD = 0;
constexpr DWORD NIM_MODIFY = 1;
constexpr DWORD NIM_DELETE = 2;
constexpr DWORD MF_STRING = 0;
constexpr DWORD MF_CHECKED = 8;
constexpr DWORD MF_SEPARATOR = 0x800;
constexpr DWORD TPM_RIGHTBUTTON = 2;
constexpr DWORD TPM_BOTTOMALIGN = 0x20;
constexpr DWORD MB_YESNO = 4;
constexpr DWORD MB_ICONQUESTION = 0x20;
constexpr DWORD MB_ICONERROR = 0x10;
constexpr DWORD IDYES = 6;
constexpr DWORD TME_LEAVE = 2;
constexpr DWORD CC_FULLOPEN = 2;
constexpr DWORD CC_RGBINIT = 1;
constexpr DWORD WDA_NONE = 0;
constexpr DWORD MONITOR_DEFAULTTOPRIMARY = 1;
constexpr DWORD SM_SWAPBUTTON = 23;
constexpr DWORD ES_PASSWORD = 0x20;
constexpr DWORD GENERIC_WRITE = 0x40000000;
constexpr DWORD CREATE_ALWAYS = 2;
constexpr DWORD FILE_ATTRIBUTE_TEMPORARY = 0x100;
constexpr DWORD FILE_FLAG_DELETE_ON_CLOSE = 0x04000000;
constexpr DWORD CP_UTF8 = 65001;
constexpr DWORD ERROR_ALREADY_EXISTS = 183;
constexpr DWORD ERROR_SUCCESS = 0;
constexpr DWORD ERROR_FILE_NOT_FOUND = 2;
constexpr DWORD REG_SZ = 1;
constexpr DWORD KEY_QUERY_VALUE = 1;
constexpr DWORD KEY_SET_VALUE = 2;
constexpr LONG EXCEPTION_EXECUTE_HANDLER = 1;
constexpr DWORD PSTRUCT_DUMMY = 0;

constexpr int GWL_STYLE = -16, GWL_EXSTYLE = -20, GWLP_USERDATA = -21;
constexpr int VK_BACK = 8, VK_RETURN = 13, VK_SHIFT = 16, VK_CONTROL = 17, VK_MENU = 18, VK_CAPITAL = 0x14, VK_ESCAPE = 27, VK_DELETE = 46,
              VK_LWIN = 0x5B, VK_RWIN = 0x5C, VK_LBUTTON = 1, VK_RBUTTON = 2, VK_MBUTTON = 4, VK_LSHIFT = 0xA0, VK_RSHIFT = 0xA1,
              VK_LCONTROL = 0xA2, VK_RCONTROL = 0xA3, VK_LMENU = 0xA4, VK_RMENU = 0xA5, VK_OEM_4 = 0xDB, VK_OEM_6 = 0xDD;
#define HKEY_CURRENT_USER ((HKEY)(uintptr_t)0x80000001)
#define MAKEINTRESOURCEW(i) ((LPWSTR)((ULONG_PTR)((WORD)(i))))
constexpr UINT IMAGE_ICON = 1, LR_DEFAULTCOLOR = 0;
constexpr int SM_CXSCREEN = 0, SM_CYSCREEN = 1, SM_CXICON = 11, SM_CYICON = 12, SM_CXSMICON = 49, SM_CYSMICON = 50;
#define IDC_ARROW ((LPCWSTR)32512)
#define IDC_CROSS ((LPCWSTR)32515)
#define RT_DUMMY 0
#define PWSTR_DUMMY 0
#define WDA_EXCLUDEFROMCAPTURE 0x11


// ---- functions ----
extern "C++" {
HINSTANCE GetModuleHandleW(LPCWSTR); DWORD GetModuleFileNameW(HINSTANCE, LPWSTR, DWORD); DWORD GetLastError();
HWND CreateWindowExW(DWORD, LPCWSTR, LPCWSTR, DWORD, int, int, int, int, HWND, HMENU, HINSTANCE, LPVOID);
UINT RegisterClassExW(const WNDCLASSEXW*); BOOL DestroyWindow(HWND); BOOL ShowWindow(HWND, int);
BOOL SetWindowPos(HWND, HWND, int, int, int, int, UINT); LRESULT DefWindowProcW(HWND, UINT, WPARAM, LPARAM);
LONG_PTR GetWindowLongPtrW(HWND, int); LONG_PTR SetWindowLongPtrW(HWND, int, LONG_PTR);
HCURSOR LoadCursorW(HINSTANCE, LPCWSTR); HCURSOR SetCursor(HCURSOR); HWND SetCapture(HWND); BOOL ReleaseCapture(); HWND GetCapture();
HDC GetDC(HWND); int ReleaseDC(HWND, HDC); HDC CreateCompatibleDC(HDC); BOOL DeleteDC(HDC);
HBITMAP CreateDIBSection(HDC, const BITMAPINFO*, UINT, void**, HANDLE, DWORD); HGDIOBJ SelectObject(HDC, HGDIOBJ); BOOL DeleteObject(HGDIOBJ);
BOOL BitBlt(HDC, int, int, int, int, HDC, int, int, DWORD); BOOL GdiFlush();
BOOL UpdateLayeredWindowIndirect(HWND, const UPDATELAYEREDWINDOWINFO*);
HWND FindWindowW(LPCWSTR, LPCWSTR); void PostQuitMessage(int); HMODULE LoadLibraryW(LPCWSTR); FARPROC_ GetProcAddress(HMODULE, const char*);
void Sleep(DWORD); BOOL SetThreadPriority(HANDLE, int); HANDLE GetCurrentThread(); int FillRect(HDC, const RECT*, HBRUSH); HBRUSH CreateSolidBrush(COLORREF);
BOOL SetLayeredWindowAttributes(HWND, COLORREF, BYTE, DWORD); HDWP BeginDeferWindowPos(int);
HDWP DeferWindowPos(HDWP, HWND, HWND, int, int, int, int, UINT); BOOL EndDeferWindowPos(HDWP);
BOOL GetCursorPos(POINT*); int GetSystemMetrics(int); short GetAsyncKeyState(int); short GetKeyState(int);
HWND GetForegroundWindow(); DWORD GetWindowThreadProcessId(HWND, DWORD*); int GetWindowTextW(HWND, LPWSTR, int);
BOOL GetGUIThreadInfo(DWORD, GUITHREADINFO*); int GetClassNameW(HWND, LPWSTR, int); DWORD CharLowerBuffW(LPWSTR, DWORD);
HANDLE OpenProcess(DWORD, BOOL, DWORD); BOOL QueryFullProcessImageNameW(HANDLE, DWORD, LPWSTR, DWORD*); BOOL CloseHandle(HANDLE);
HHOOK SetWindowsHookExW(int, HOOKPROC, HINSTANCE, DWORD); BOOL UnhookWindowsHookEx(HHOOK); LRESULT CallNextHookEx(HHOOK, int, WPARAM, LPARAM);
HANDLE CreateEventW(SECURITY_ATTRIBUTES*, BOOL, BOOL, LPCWSTR); BOOL SetEvent(HANDLE); DWORD WaitForSingleObject(HANDLE, DWORD);
DWORD GetCurrentThreadId(); DWORD GetCurrentProcessId();
BOOL PostThreadMessageW(DWORD, UINT, WPARAM, LPARAM); BOOL PostMessageW(HWND, UINT, WPARAM, LPARAM);
BOOL PeekMessageW(MSG*, HWND, UINT, UINT, UINT); int GetMessageW(MSG*, HWND, UINT, UINT); BOOL TranslateMessage(const MSG*); LRESULT DispatchMessageW(const MSG*);
UINT_PTR SetTimer(HWND, UINT_PTR, UINT, void*); BOOL KillTimer(HWND, UINT_PTR);
DWORD MsgWaitForMultipleObjects(DWORD, const HANDLE*, BOOL, DWORD, DWORD); UINT RegisterWindowMessageW(LPCWSTR);
HANDLE CreateMutexW(SECURITY_ATTRIBUTES*, BOOL, LPCWSTR);
LSTATUS RegOpenKeyExW(HKEY, LPCWSTR, DWORD, DWORD, HKEY*); LSTATUS RegCloseKey(HKEY);
LSTATUS RegQueryValueExW(HKEY, LPCWSTR, DWORD*, DWORD*, LPBYTE, DWORD*);
LSTATUS RegCreateKeyExW(HKEY, LPCWSTR, DWORD, LPWSTR, DWORD, DWORD, SECURITY_ATTRIBUTES*, HKEY*, DWORD*);
LSTATUS RegSetValueExW(HKEY, LPCWSTR, DWORD, DWORD, const BYTE*, DWORD); LSTATUS RegDeleteValueW(HKEY, LPCWSTR);
LPTOP_LEVEL_EXCEPTION_FILTER SetUnhandledExceptionFilter(LPTOP_LEVEL_EXCEPTION_FILTER); void GetLocalTime(SYSTEMTIME*);
BOOL QueryPerformanceCounter(LARGE_INTEGER*); BOOL QueryPerformanceFrequency(LARGE_INTEGER*);
DWORD GetTempPathW(DWORD, LPWSTR); DWORD GetEnvironmentVariableW(LPCWSTR, LPWSTR, DWORD);
HANDLE CreateFileW(LPCWSTR, DWORD, DWORD, SECURITY_ATTRIBUTES*, DWORD, DWORD, HANDLE);
int MultiByteToWideChar(UINT, DWORD, const char*, int, LPWSTR, int); int WideCharToMultiByte(UINT, DWORD, LPCWSTR, int, char*, int, const char*, BOOL*);
BOOL Shell_NotifyIconW(DWORD, NOTIFYICONDATAW*); HINSTANCE ShellExecuteW(HWND, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, int);
HMENU CreatePopupMenu(); BOOL AppendMenuW(HMENU, UINT, UINT_PTR, LPCWSTR); BOOL TrackPopupMenu(HMENU, UINT, int, int, int, HWND, const RECT*); BOOL DestroyMenu(HMENU);
BOOL SetForegroundWindow(HWND); int MessageBoxW(HWND, LPCWSTR, LPCWSTR, UINT);
BOOL EnumDisplayMonitors(HDC, const RECT*, MONITORENUMPROC, LPARAM); HMONITOR MonitorFromWindow(HWND, DWORD); BOOL GetMonitorInfoW(HMONITOR, MONITORINFO*);
UINT GetDpiForWindow(HWND); BOOL SetWindowDisplayAffinity(HWND, DWORD); BOOL GetWindowRect(HWND, RECT*); BOOL GetClientRect(HWND, RECT*);
BOOL IsIconic(HWND); BOOL IsWindowVisible(HWND); BOOL InvalidateRect(HWND, const RECT*, BOOL); BOOL UpdateWindow(HWND);
HDC BeginPaint(HWND, PAINTSTRUCT*); BOOL EndPaint(HWND, const PAINTSTRUCT*); BOOL TrackMouseEvent(TRACKMOUSEEVENT*); HWND SetFocus(HWND);
BOOL ChooseColorW(CHOOSECOLORW*); BOOL DestroyIcon(HICON); UINT timeBeginPeriod(UINT); UINT timeEndPeriod(UINT); UINT GetDoubleClickTime(); DWORD GetTickCount(); HANDLE LoadImageW(HINSTANCE, LPCWSTR, UINT, int, int, UINT); BOOL RegisterHotKey(HWND, int, UINT, UINT); BOOL UnregisterHotKey(HWND, int);
FILE* _wfopen(const wchar_t*, const wchar_t*);
}
typedef const char* PCSTR_;

// ---- GDI+ subset ----
#define PixelFormat32bppARGB 0x26200A
#define PixelFormat32bppPARGB 0xE200B
namespace Gdiplus {
typedef float REAL; typedef unsigned char BYTE_; typedef UINT ARGB; typedef UINT GraphicsState;
enum Status { Ok = 0, GenericError = 1 };
enum SmoothingMode { SmoothingModeAntiAlias = 4 }; enum PixelOffsetMode { PixelOffsetModeHalf = 4 };
enum TextRenderingHint { TextRenderingHintAntiAliasGridFit = 3 }; enum CompositingMode { CompositingModeSourceOver = 0, CompositingModeSourceCopy = 1 };
enum InterpolationMode { InterpolationModeHighQualityBilinear = 6, InterpolationModeNearestNeighbor = 5 };
enum CombineMode { CombineModeReplace = 0, CombineModeIntersect = 1 }; enum Unit { UnitPixel = 2 };
enum LineCap { LineCapFlat = 0, LineCapSquare = 1, LineCapRound = 2 }; enum LineJoin { LineJoinRound = 2 }; enum FillMode { FillModeAlternate = 0 };
enum StringAlignment { StringAlignmentNear = 0, StringAlignmentCenter = 1, StringAlignmentFar = 2 };
enum StringTrimming { StringTrimmingEllipsisCharacter = 3 }; enum StringFormatFlags { StringFormatFlagsNoWrap = 0x1000 };
enum FontStyle { FontStyleRegular = 0, FontStyleBold = 1 }; typedef int PixelFormat;
struct PointF { REAL X, Y; PointF() : X(0), Y(0) {} PointF(REAL x, REAL y) : X(x), Y(y) {} };
struct Point { INT X, Y; Point() : X(0), Y(0) {} Point(INT x, INT y) : X(x), Y(y) {} };
struct RectF { REAL X, Y, Width, Height; RectF() : X(0), Y(0), Width(0), Height(0) {} RectF(REAL x, REAL y, REAL w, REAL h) : X(x), Y(y), Width(w), Height(h) {} };
struct Rect { INT X, Y, Width, Height; Rect() : X(0), Y(0), Width(0), Height(0) {} Rect(INT x, INT y, INT w, INT h) : X(x), Y(y), Width(w), Height(h) {} };
class Color { public:
  Color(); Color(BYTE r, BYTE g, BYTE b); Color(BYTE a, BYTE r, BYTE g, BYTE b); BYTE GetA() const; BYTE GetR() const; BYTE GetG() const; BYTE GetB() const; };
struct GdiplusStartupInput { UINT GdiplusVersion = 1; GdiplusStartupInput() {} };
Status GdiplusStartup(ULONG_PTR*, const GdiplusStartupInput*, void*); void GdiplusShutdown(ULONG_PTR);
class FontFamily { public: FontFamily(const WCHAR*); bool IsAvailable() const; static const FontFamily* GenericSansSerif(); FontFamily* Clone() const; };
class Font { public: Font(const FontFamily*, REAL, INT = 0, Unit = UnitPixel); };
class StringFormat { public: StringFormat(); StringFormat(const StringFormat*); static const StringFormat* GenericTypographic();
  Status SetAlignment(StringAlignment); Status SetLineAlignment(StringAlignment); Status SetTrimming(StringTrimming); Status SetFormatFlags(INT); };
class Brush { public: virtual ~Brush() {} };
class SolidBrush : public Brush { public: SolidBrush(const Color&); };
class LinearGradientBrush : public Brush { public: LinearGradientBrush(const RectF&, const Color&, const Color&, REAL angle, BOOL scalable = FALSE); };
class Pen { public: Pen(const Color&, REAL = 1.0f); Status SetStartCap(LineCap); Status SetEndCap(LineCap); Status SetLineJoin(LineJoin);
  Status SetColor(const Color&); Status SetWidth(REAL); };
class GraphicsPath { public: GraphicsPath(); Status AddArc(REAL, REAL, REAL, REAL, REAL, REAL); Status AddEllipse(REAL, REAL, REAL, REAL);
  Status AddRectangle(const RectF&); Status CloseFigure(); Status SetFillMode(FillMode); };
class Image { public: virtual ~Image() {} };
class Bitmap : public Image { public: Bitmap(INT, INT, PixelFormat); Bitmap(INT, INT, INT, PixelFormat, BYTE*); Status GetHICON(HICON*); Status GetPixel(INT, INT, Color*) const; };
class Graphics { public:
  Graphics(Image*); Graphics(HDC);
  Status SetSmoothingMode(SmoothingMode); Status SetPixelOffsetMode(PixelOffsetMode); Status SetTextRenderingHint(TextRenderingHint);
  Status SetCompositingMode(CompositingMode); Status SetInterpolationMode(InterpolationMode);
  Status ScaleTransform(REAL, REAL); Status TranslateTransform(REAL, REAL); Status ResetTransform();
  Status SetClip(const Rect&, CombineMode = CombineModeReplace); Status SetClip(const RectF&, CombineMode = CombineModeReplace);
  Status SetClip(const GraphicsPath*, CombineMode = CombineModeReplace); Status ResetClip();
  GraphicsState Save(); Status Restore(GraphicsState); Status Clear(const Color&);
  Status FillRectangle(const Brush*, const RectF&); Status FillRectangle(const Brush*, const Rect&);
  Status FillRectangle(const Brush*, REAL, REAL, REAL, REAL); Status FillRectangle(const Brush*, INT, INT, INT, INT);
  Status FillEllipse(const Brush*, REAL, REAL, REAL, REAL); Status FillEllipse(const Brush*, INT, INT, INT, INT);
  Status FillPath(const Brush*, const GraphicsPath*); Status FillPie(const Brush*, REAL, REAL, REAL, REAL, REAL, REAL);
  Status FillPolygon(const Brush*, const PointF*, INT);
  Status DrawEllipse(const Pen*, REAL, REAL, REAL, REAL); Status DrawEllipse(const Pen*, INT, INT, INT, INT);
  Status DrawArc(const Pen*, REAL, REAL, REAL, REAL, REAL, REAL);
  Status DrawLine(const Pen*, REAL, REAL, REAL, REAL); Status DrawLine(const Pen*, INT, INT, INT, INT);
  Status DrawLines(const Pen*, const PointF*, INT); Status DrawPath(const Pen*, const GraphicsPath*); Status DrawPolygon(const Pen*, const PointF*, INT);
  Status DrawRectangle(const Pen*, REAL, REAL, REAL, REAL); Status DrawRectangle(const Pen*, INT, INT, INT, INT);
  Status DrawString(const WCHAR*, INT, const Font*, const RectF&, const StringFormat*, const Brush*);
  Status MeasureString(const WCHAR*, INT, const Font*, const PointF&, const StringFormat*, RectF*);
  Status DrawImage(Image*, INT, INT, INT, INT); Status DrawImage(Image*, const RectF&, REAL, REAL, REAL, REAL, Unit);
};
}  // namespace Gdiplus
