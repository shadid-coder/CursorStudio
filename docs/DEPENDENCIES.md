# Dependency list

## Third-party code
**None.** No NuGet/vcpkg/pip/npm packages, no vendored libraries. The JSON reader/writer, settings store and all
rendering/UI code are in this repository.

## Windows system components used (all ship with Windows 10/11; none are downloaded)
| Component | Used for |
|---|---|
| `user32`, `gdi32` | windows, layered overlays, hooks, hotkeys, DIB sections, screen read for zoom lens |
| `gdiplus` | anti-aliased drawing of every effect and the dashboard |
| `shell32` | tray icon, "open data folder" |
| `advapi32` | per-user autostart registry value (only if the user enables it, installed mode only) |
| `comdlg32` | standard Windows colour picker dialog |
| `winmm` | `timeBeginPeriod(1)` for smooth frame pacing |
| `Segoe UI` font | UI text (falls back to the generic sans-serif font) |

Explicitly **not** linked: `ws2_32`, `wininet`, `winhttp`, `urlmon`, `iphlpapi`, `dnsapi` (enforced by `scripts/audit_privacy.py`).

## Build tools
| Tool | Version | Needed for |
|---|---|---|
| Visual Studio 2022 / Build Tools (MSVC, Windows 10/11 SDK) | 17.x | building the exe (or MinGW-w64 >= 11 as an alternative) |
| CMake | >= 3.20 | build system |
| Inno Setup | 6.x | optional installer |
| Python | >= 3.8 | optional audit scripts (`scripts/*.py`); Pillow only for `tools/make_icon.py` |
| winget | Windows 10/11 built-in | optional `install-build-tools.cmd` |
| GitHub Actions | hosted | optional cloud build (`.github/workflows/build.yml`) |
| g++ / clang++ | C++17 | optional: portable-core unit tests on any OS |

## Runtime requirements
Windows 10 version 2004 or newer recommended (Windows 11 fully supported). Per-monitor-v2 DPI awareness needs
Windows 10 1703+. "Hide dashboard from capture" needs Windows 10 2004+ (silently ignored on older builds).
x64 only. No administrator rights.

## Linux build (new in 1.2.0)
| Component | Package (Debian/Ubuntu) | Used for |
|---|---|---|
| Xlib | `libx11-6` / `libx11-dev` | windows, pointer/keyboard polling, shortcuts |
| XShape (libXext) | `libxext6` / `libxext-dev` | click-through input region, shaped dimming window |
| Cairo | `libcairo2` / `libcairo2-dev` | anti-aliased drawing of every effect and the control panel |
| g++ >= 9, pkg-config | `g++ pkg-config` | build (CMake optional: `scripts/build_linux.sh` works without it) |
| xvfb (optional) | `xvfb` | CI self-test under a virtual X server |
| `xrandr` (optional, runtime) | `x11-xserver-utils` | read monitor layout; without it the whole X screen is treated as one monitor |
No third-party source code, no network libraries. Runtime: X11 session + compositing window manager (Wayland: use the X11 session).
