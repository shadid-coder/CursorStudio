# Changelog

## 1.2.0 - smooth rendering, a real way to quit, and a Linux version
**Fixes for the problems reported after running 1.1.3 on Windows**
* **Effects were not smooth -> render engine rewritten.** Root causes found in the 1.1.3 source: (1) one full-monitor layered window
  per screen was re-pushed to the compositor on every cursor move; (2) rendering shared the UI thread with the dashboard/tray (frozen
  while the dashboard was open or dragged); (3) when idle the loop polled only every 100 ms, so movement started with a visible lag;
  (4) the ring always trailed the real pointer by 1-2 frames. Now: every effect is a small *sprite window* (ring, each ripple, trail,
  lens, HUD pills) or a cheap solid band (spotlight) - moving one is a single `SetWindowPos`; rendering runs on its own thread,
  paced to the display refresh with `DwmFlush` (fallback: timer); idle polling is ~120 Hz; the cursor is extrapolated a few ms
  ahead (`Lag compensation`, on by default, unit-tested). The dashboard shows live fps / CPU ms per frame under *Settings -> About*.
* **App could only be closed with Task Manager -> five ways to quit.** The window's X only hid the app to the tray (which Windows 11
  often hides in the overflow menu) and no Exit button existed. Now: an **Exit** button in the dashboard header; **Settings -> Closing
  this window: Ask / Keep in tray / Exit** (default *Ask*: Yes = exit, No = keep in tray); global shortcut **Ctrl+Alt+Q**; tray menu
  *Exit*; and `PrivateCursorStudio.exe --quit` from any command line (also asks a hidden instance to exit cleanly).
**New**
* **Linux version (X11 + Cairo)** - same effects model and settings file format, control panel window, global shortcuts, presets,
  drawing mode, presentation mode, optional keystroke display with the same privacy policy, `.deb` and portable `tar.gz`.
  Zoom lens is not available on Linux in this release (see README).
**Verification**: 53 unit tests (new: cursor predictor), privacy audit extended with Linux rules, Linux selftest (17 offline pixel
checks + 5 X11 window checks under Xvfb), Windows layer type-check updated for the new engine.

## 1.1.3
* **Windows now compiles, links and passes the 52 unit tests on a real MSVC runner.** The only failure left was the privacy audit
  comparing paths with `/` while Windows uses `\`: audit now normalises paths (`as_posix`).
* `build.ps1`: non-fatal check failures (audit, self-test, installer) no longer stop packaging; the portable ZIP / installer are
  still produced, a summary is printed and the script exits with an error so nothing is hidden. CI uploads artifacts `if: always()`.
* App icon re-encoded in classic BMP frames (PNG only at 256 px) for maximum compatibility with Inno Setup and old tools.

## 1.1.2
* Fixed Windows link error (LNK1169): the whole project now uses the same static C++ runtime (/MT). First version whose Windows code compiled on a real MSVC (GitHub runner).
* CI: silenced the Node 20 deprecation warning.

## 1.1.1
* Fixed GitHub Actions: scripts run via `sh` (upload drops the executable bit); `build.ps1` detects Visual Studio 2022 or 2026 and falls back to CMake's default generator; added `.gitattributes`.

## 1.1.0
* **Apps:** embedded multi-size application icon (exe, taskbar, tray, dashboard, installer); double-click `build.cmd` and
  `install-build-tools.cmd` (winget); `build.ps1` auto-detects Visual Studio/CMake, runs audit + self-test, builds portable ZIP
  and Setup.exe, writes SHA-256 sums; GitHub Actions workflow builds and publishes both on a real Windows runner.
* **`--selftest` mode:** headless smoke test of the real Windows code (GDI+, pixel assertions, layered overlay, persistence).
* **Cursor highlight: hide when idle** (0-30 s, off by default) with smooth fade and zero CPU while hidden.
* **Verification:** Windows-layer type-check against stub headers (`scripts/typecheck_win.sh`) - found and fixed 3 real bugs
  (missing include, non-ASCII path display, printf width); `scripts/verify_all.sh`; audit extended to 22 rules; 52 unit tests.
* Fixed: presentation mode now restores the effects on/off switch.

## 1.0.0
* Initial release: highlight, ripples, trail, spotlight, zoom lens, drawing, presentation mode, click counter, privacy-filtered
  keystroke display, themes/presets, shortcuts, multi-monitor, portable mode, emergency hide, dashboard.
