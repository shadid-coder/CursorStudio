# Private Cursor Studio

A fast, **fully offline** cursor highlighter and screen-annotation tool for **Windows 10/11 and Linux (X11)**, built for
OBS recordings, live streams, presentations and teaching. No telemetry, no network code, no administrator
rights, no hidden processes.

## Get the app (3 ways, easiest first)

> **Honest status (v1.2.0).** Windows: 1.1.3 compiled and passed all tests on a real MSVC runner; **1.2.0 replaces the whole render
> path** and has been type-checked against Windows-API stubs but not yet run on Windows by the author - the CI job and the app's own
> `--selftest` (creates the real windows, runs every effect, checks pixels) are the first real test. Linux: built and self-tested
> here, and run under a virtual X server; transparency/compositing, global shortcuts and multi-monitor need a manual test on a
> real desktop. Exact lists: `docs/TESTING.md`.

1. **No tools needed - let GitHub build it.** Push this folder to a GitHub repo. The included workflow
   (`.github/workflows/build.yml`) builds on a real Windows runner, runs all tests and the `--selftest`, and publishes
   `PrivateCursorStudio-1.2.0-portable.zip` and `PrivateCursorStudio-1.2.0-setup.exe` under *Actions -> Artifacts*
   (tag `v1.2.0` to also attach them to a Release).
2. **On your PC, two double-clicks.** Double-click `install-build-tools.cmd` once (winget installs Visual Studio Build Tools,
   CMake, Inno Setup), then double-click `build.cmd`. The finished app appears in `dist\` (portable ZIP + Setup.exe).
3. **Command line:** `.\build.ps1 -Installer`, or on Linux/macOS `./build-mingw.sh` (MinGW-w64 cross-compile).

Run the portable app by unzipping and starting `PrivateCursorStudio.exe` (keep `portable.flag` beside it), or run
the Setup.exe for a normal per-user install with Start-menu entry, uninstaller and optional desktop shortcut (no admin rights).

## How to quit (Windows)
Exit button (top right of the dashboard) - **Ctrl+Alt+Q** - tray menu -> Exit - closing the dashboard window (it asks: Yes = exit,
No = keep in tray; change under *Settings -> Closing this window*) - or run `PrivateCursorStudio.exe --quit` in any terminal.

## Linux (X11)
Download `private-cursor-studio_1.2.0_amd64.deb` (`sudo apt install ./private-cursor-studio_1.2.0_amd64.deb`) or the portable
`private-cursor-studio-1.2.0-linux-x86_64.tar.gz` (extract, run `./private-cursor-studio`) from the *Actions -> Artifacts* of the
same GitHub workflow, or build it: `sh scripts/build_linux.sh` (needs `g++ pkg-config libx11-dev libxext-dev libcairo2-dev`).
* Needs an **X11 session with a compositing window manager** (GNOME/KDE/Xfce/Cinnamon/MATE on Xorg; on Wayland choose the
  "Xorg/X11" session at login - overlays and global cursor tracking do not work for native Wayland windows). Without a compositor the
  effects stay disabled (so they never appear as solid boxes) unless you pass `--force`.
* Control panel window with toggles, sliders, styles, colours, presets, Drawing/Presentation/Emergency-hide and **Exit**. Closing the
  panel keeps the effects running; reopen with `private-cursor-studio` (again) or `--panel` or **Ctrl+Alt+F9**.
* Quit: **Exit** button, **Ctrl+Alt+Q**, `private-cursor-studio --quit`, or Ctrl+C in the terminal.
* Same shortcuts as Windows. Portable mode: `portable.flag` next to the binary (data in `./data`), otherwise `~/.config/PrivateCursorStudio`.
* Not in the Linux build (yet): zoom lens, per-monitor DPI handling beyond what X reports, tray icon. Monitors are read once at start and every 10 s
  with `xrandr --listmonitors` (the only helper command the app ever runs; it only reads geometry).

## Features

| Area | What you get |
|---|---|
| Cursor highlight | Ring, filled disc, crosshair, rotating dashed ring, laser dot. Breathing/rotation animation, colour, size, thickness, opacity, optional follow-smoothing, **optional auto-hide when the cursor is idle** |
| Click ripples | Separate colours for left / right / middle; ring changes colour while a button is held |
| Trail | Fading tail, solid or rainbow |
| Spotlight | Dims everything except a soft-edged circle around the cursor (only the changed area is redrawn) |
| Zoom lens | Magnifier following the cursor, 1.25x - 8x, hotkeys to zoom in/out |
| Drawing | Pen, marker, arrow, rectangle, ellipse; undo, clear, auto-fade, per-tool width. Drawn on a click-through overlay, never saved to disk |
| Presentation mode | One switch applies the Presentation preset, hides the dashboard, and restores your settings when you stop |
| Click counter | Left / right / middle / double-click counts (counts only, no positions or history) |
| Keystroke display | **Off by default.** Shortcuts-only by default (Ctrl+C, F5...). Never shows passwords, password managers, sign-in windows or excluded apps. Nothing is logged |
| Themes & presets | 5 colour themes, 6 built-in presets, unlimited user presets (look only; never touches shortcuts or system options) |
| Multi-monitor | Effects follow the cursor across monitors, per-monitor DPI aware, hot-plug aware; "all monitors" or "cursor's monitor only" |
| Shortcuts | 12 global shortcuts, all re-bindable with conflict detection |
| Emergency hide | One shortcut (`Ctrl+Alt+Shift+H`) hides every overlay, closes the dashboard and **removes all input hooks** instantly |
| Smoothness | Own render thread, sprite windows, vsync pacing, lag compensation (v1.2) |
| Portable mode | Put `portable.flag` next to the exe: data stays in `.\data`, registry is never touched |
| Dashboard | Custom-drawn dark/light UI with animated controls, live effect preview, sidebar navigation, toast messages. Excluded from screen capture by default |

## Default shortcuts

| Shortcut | Action |
|---|---|
| Ctrl+Alt+F1 | Toggle all effects |
| Ctrl+Alt+F2 / F3 | Toggle spotlight / zoom lens |
| Ctrl+Alt+Up / Down | Zoom lens magnification up / down |
| Ctrl+Alt+F4 | Drawing mode (Esc exits; Ctrl+Z undo; Del clear; 1-5 tools; C colour; `[` `]` size; right-click undo) |
| Ctrl+Alt+F8 | Clear drawings |
| Ctrl+Alt+F5 | Presentation mode |
| Ctrl+Alt+F6 | Toggle keystroke display |
| Ctrl+Alt+F7 | Reset click counter |
| Ctrl+Alt+F9 | Show dashboard |
| **Ctrl+Alt+Shift+H** | **Emergency hide / restore** |
| **Ctrl+Alt+Q** | **Quit the application** |

## Using it with OBS

* Add a **Display Capture** source. Overlays are normal top-most windows, so they appear in display capture
  (Windows 10 1903+ "Windows 10 (1903 and up)" capture method is recommended).
* **Window Capture and Game Capture do not see overlays** - this is a Windows limitation for any overlay tool.
* The dashboard hides itself from capture by default (Settings -> "Hide this dashboard from screen capture").
* Exclusive-fullscreen games cannot show overlays. Use borderless/windowed mode.
* Elevated (administrator) windows do not send mouse events to a normal-rights program (Windows UIPI), so
  click ripples will not trigger over them. The app deliberately does not ask for administrator rights.

## Build & verify commands

```
build.cmd                     double-click: build + test + self-test + portable ZIP + installer
.\build.ps1 [-Installer]      same, from PowerShell
./build-mingw.sh              cross-compile on Linux/macOS
./scripts/verify_all.sh       everything verifiable without Windows (unit tests, privacy audit, static + type-check)
PrivateCursorStudio.exe --selftest   on Windows: renders every effect, checks pixels, round-trips settings; exit code 0 = OK
```
Details: `docs/BUILD.md`. Dependencies: `docs/DEPENDENCIES.md` (Windows system DLLs only, no third-party code).

## Privacy in one paragraph

The program contains no networking code (verified by `scripts/audit_privacy.py`), makes no network requests,
has no updater, telemetry or analytics, spawns no other processes, and never requests administrator rights.
It writes only `settings.json`, user presets, a small event log (`app.log`, never key or text content) and
`crash.log` (exception code only) to its data folder. The keyboard hook exists **only** while keystroke display
is switched on, filters each key before it is even queued, and is removed by Emergency hide. Full details in
`docs/SECURITY.md`.

## Project layout

```
src/core/   portable C++17 core: json, settings, presets, store, hotkeys, privacy filter, animation math, annotations
src/win/    Windows layer: app, overlay, effects (GDI+), input thread (hooks), dashboard + UI toolkit, platform
tests/      52 unit tests for the core (run with sanitizers)
scripts/    verify_all.sh, run_tests.sh, audit_privacy.py, static_check.py, typecheck_win.sh
tools/      winstub/ (Windows-API stub headers for the type-check), make_icon.py (generates the app icon)
resources/  app.ico, app.rc, app.manifest
installer/  Inno Setup script (per-user, no admin)
docs/       BUILD, DEPENDENCIES, SECURITY, TESTING, reports/
```

## Known limitations

* Password boxes inside **web pages** cannot be detected by any desktop program; browsers are therefore paused for
  typing display by default (shortcuts such as Ctrl+T are still shown).
* Key labels for punctuation use US-layout names. Letters use the key's VK code, so non-Latin layouts show Latin
  labels in "All keys" mode.
* Overlay pixel sizes are physical pixels (not scaled per monitor DPI); adjust sizes per display if needed.
* Very large (8K+) displays: spotlight/zoom redraw only the area around the cursor, but initial dimming of the
  whole monitor is a one-time full repaint.
