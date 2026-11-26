# Testing report - Private Cursor Studio 1.2.0

**Environment of this report:** Linux sandbox, g++ 13.3, Xvfb (virtual X server, no compositor), no network, **no Windows**.
Therefore: the portable core and the Linux app were compiled/tested here; the Windows layer was only statically checked here
(v1.1.3 of it compiled and passed on a real MSVC runner in the author's GitHub Actions; v1.2.0 changed the render path).

## 1. Executed and PASSED (evidence in `docs/reports/`)

| Check | Result | Command |
|---|---|---|
| Core unit tests, 53 tests (new: cursor-prediction), AddressSanitizer + UBSan, `-Wall -Wextra -Wpedantic -Wshadow -Werror` | **53/53 passed, 0 failed checks** | `./scripts/run_tests.sh` |
| Privacy/security audit, 28 mechanical rules over all sources (6 Linux-specific) | **all passed** | `python3 scripts/audit_privacy.py` |
| Static consistency of the Windows layer (balanced braces, every declared member defined, every definition declared) | **ok, 0 findings** | `python3 scripts/static_check.py` |
| **Type-check of the entire Windows layer** (`src/win/*.cpp`, 11 files incl. new `sprite.cpp`, `engine.cpp`) against stub Windows/GDI+ headers with `-Wall -Wextra -Wshadow -Werror` | **clean** | `./scripts/typecheck_win.sh` |
| **Linux app**: compiled with `-Wall -Wextra -Wshadow`, no warnings; `--selftest` = 17 offline checks (real Cairo pixels: ring opaque on circumference / transparent centre, all 5 styles, ripple, spotlight hole transparent + dim outside, all annotation tools, key pill / counter / banner text, every default shortcut maps to an X11 key, settings round-trip, **keystroke privacy: typing hidden, password managers blocked**) | **17/17 passed** | `build-lx/private-cursor-studio --selftest` |
| **Linux under a real X server (Xvfb)**: 5 more checks (ARGB click-through window created, drawn, moved, hidden) + full app run: control panel opens and renders, ring and trail follow a scripted pointer, second instance only re-opens the panel, `--quit` exits cleanly, settings/log written | **22/22 passed; screenshots inspected** | `xvfb-run build-lx/private-cursor-studio --selftest` |
| Linux packaging: `.deb` (control file, files, dependencies) and portable `tar.gz` | built and listed | `sh scripts/build_linux.sh` |

**What the type-check proves and does not prove.** `tools/winstub/winstub.hpp` declares the Win32/GDI+ subset the app uses
(with the real overload sets). Compiling against it verifies the app's *own* interfaces: names, signatures, overload
resolution, const-correctness, includes, member access. It does **not** prove the real SDK accepts every call (typedef
widths, exact SDK signatures). It already paid for itself - see section 4.

### What the 50 unit tests cover
* **JSON** (4): round trip, 16 malformed inputs rejected, 5000-deep nesting rejected without crash, Unicode/surrogates.
* **Settings & persistence** (15, includes numeric-overflow rejection): privacy-safe defaults, full-field round trip, hostile values clamped (1e9, negative, wrong type, bad colour, control chars), invalid/duplicate shortcuts repaired, presets never change system options or shortcuts, themes change colours only, atomic save leaves no `.tmp`, missing file, corrupt file quarantined with defaults kept, oversized file rejected, wrong root type, preset-name sanitising (path traversal, reserved names, length), user-preset save/load/delete.
* **Privacy filter** (14): default mode never shows plain typing (all 256 keys x shift), Enter/Backspace/Tab/Space hidden, shortcuts shown with correct labels, AltGr combos hidden, modifiers alone hidden, IME/synthetic keys hidden, **password focus blocks every key in every mode**, unknown foreground (lock screen) blocks everything, all built-in blocked apps, user exclusions (case-insensitive), sensitive titles (9 phrasings incl. other languages), browser pause, "All keys" labels (case, caps lock, Shift+digit), and an exhaustive 256 x 16 property sweep.
* **Shortcuts** (3): parse/format round trip, 10 invalid forms rejected, duplicate/invalid detection.
* **Idle-hide** (2): fade curve incl. zero-fade-time and negative idle; setting default/round-trip/clamp.
* **Animation/geometry/model** (14): easing bounds, HSV colours, smoothing, ripple expiry/cap, trail aging/jitter/cap, click counter (double-click rules, reset), key label coalescing/trim/fade, zoom source rectangle stays inside any monitor (including negative coordinates), spotlight feather monotonic, arrow head (no NaN on zero length), rect helpers, annotation tools/undo/clear/fade/prune/limits.

## 2. NOT executed - requires manual testing

### 2a. v1.2.0 fixes you reported - please confirm on Windows 11 (these are the acceptance tests)
| ID | Check | Steps | Expected |
|---|---|---|---|
| W-01 | **Smoothness** | Ring on, default settings; move the mouse in fast circles; also with Spotlight on | Ring stays glued to the pointer, no stutter; *Settings -> About* shows ~display-refresh fps and well under 1 ms CPU per frame |
| W-02 | Smooth while dashboard busy | Open dashboard, drag its title bar around while moving the mouse over another monitor/area | Ring keeps following (it lives on its own thread) |
| W-03 | Lag compensation | Toggle *Lag compensation* off/on under Effects | On: ring centred on the pointer during motion; off: trails slightly |
| W-04 | **Quit: Exit button** | Click **Exit** (dashboard top-right) | Process disappears from Task Manager within ~1 s, no overlay left |
| W-05 | **Quit: window X** | Click the window's X | Asks Yes/No/Cancel; Yes exits; No keeps tray; *Settings -> Closing this window* can make it permanent |
| W-06 | **Quit: shortcut** | Ctrl+Alt+Q | Exits |
| W-07 | **Quit: command line** | While running (even hidden): `PrivateCursorStudio.exe --quit` | Running instance exits |
| W-08 | Spotlight | Enable; move across monitors | Four dim bands + soft hole move together, no tearing seams |
| W-09 | Click ripples / counter / keys | As M-04, M-10, M-11 below | Unchanged behaviour |
| W-10 | Drawing mode | As M-08 below | Strokes on a transparent layer, Esc restores click-through |

### 2b. Linux - manual (needs a real desktop with a compositor)
| ID | Check | Expected |
|---|---|---|
| L-01 | Transparency | Ring/ripple/spotlight are see-through (not black boxes); click-through works (you can click the windows below) |
| L-02 | Smoothness | Ring follows the pointer smoothly on your refresh rate |
| L-03 | Global shortcuts | Ctrl+Alt+F1 / F2 / F4 / F5 / Shift+H / Q work; if the desktop already owns one, the log (`app.log`) says so and you can rebind in `settings.json` |
| L-04 | Drawing mode | Ctrl+Alt+F4 draws; Esc exits; Ctrl+Z / Del / 1-5 / C / [ ] work |
| L-05 | Multi-monitor | With 2 monitors, effects follow the cursor; "cursor's monitor only" works |
| L-06 | Keystroke display | Enable; Ctrl+C shows; plain typing does not; nothing in a password-manager window |
| L-07 | Quit | Exit button, Ctrl+Alt+Q, `--quit` |
| L-08 | .deb | `sudo apt install ./private-cursor-studio_1.2.0_amd64.deb`; menu entry appears; `sudo apt remove private-cursor-studio` |

### 2c. Original Windows checklist (all features of earlier versions)

The following are implemented in `src/win/` but have **never been compiled or run**. Treat every item as untested.

**Step 0 - first build + built-in self-test.** Run `build.cmd` (or let CI run it). After building, `build.ps1` and CI execute
`PrivateCursorStudio.exe --selftest`, which on a real Windows desktop: starts GDI+; renders every highlight style; **asserts real
pixels** (ring opaque on its circumference, transparent in the centre and far away, idle-fade 0 draws nothing, ripple visible
mid-animation and gone when expired); renders key labels, counter, hint banner and strokes; creates a real layered overlay
window and renders full, incremental, draw-mode and master-off frames (spotlight, zoom, trail, ripples, annotations all on);
round-trips settings and presets on the local file system. Report: `%TEMP%\pcs_selftest.txt`; exit code 0 = pass.
This replaces M-03..M-06 *crash* risk, but not the visual/behavioural judgement below (does it *look* right).
Expect the possibility of small compile errors on the first real build (typedef widths, exact SDK signatures). Report/fix them first. Expect the possibility of small compile errors (Win32/GDI+ API details cannot be checked without
the SDK). Report/fix them first. Then run `ctest` (core tests) on Windows as a second confirmation (MSVC, 32/64-bit `long` differences).

### Manual checklist (tick each; "Expected" is the pass condition)
| ID | Feature | Steps | Expected |
|---|---|---|---|
| M-01 | Start/shutdown | Launch; exit from tray menu | Tray icon appears; exit removes icon, no process left (Task Manager), no stuck overlays |
| M-02 | Single instance | Launch twice | Second launch exits; first shows its dashboard |
| M-03 | Highlight styles | Cycle Ring/Disc/Cross/Dashed/Laser | Follows the cursor with no visible lag; breathing/rotation animates |
| M-04 | Click ripples | Left/right/middle click | Three distinct colours; ring recolours while held; no ripple when hook idle |
| M-05 | Trail | Enable, move quickly; try Rainbow | Smooth fading tail |
| M-06 | Spotlight | Enable; move across monitors | Rest of screen dimmed; hole follows; soft edge; no flicker; low CPU |
| M-07 | Zoom lens | Enable; hotkeys zoom in/out | Magnified live content; **no recursive feedback (lens must not show itself or other overlay pixels)**; edges of screen OK |
| M-08 | Drawing | Ctrl+Alt+F4; draw each tool; Ctrl+Z, Del, Esc, 1-5, C, [ ] | Strokes appear **including over fully transparent areas** (alpha-1 hit-test trick); Esc restores click-through; apps below usable again |
| M-09 | Auto-fade | Set 3 s fade | Strokes fade and disappear |
| M-10 | Click counter | Enable; click/double-click; reset hotkey | Counts match; double counted once per pair |
| M-11 | Keystrokes default | Enable; type in Notepad | **Letters are NOT shown**; Ctrl+C, F5 shown |
| M-12 | Password safety | Focus a Win32 password box (e.g. Run-as dialog / RDP prompt), type | Nothing shown |
| M-13 | Exclusions | Add Notepad via "Add the app I switch to"; press Ctrl+C there | Nothing shown |
| M-14 | Browser pause | "All keys" mode in Chrome/Edge | Typing hidden; Ctrl+T shown |
| M-15 | Hook lifecycle | Toggle keystrokes off; check with a hook-listing tool (e.g. Process Explorer / WinDbg / `Get-Process` handles) | No keyboard hook while off or after emergency hide |
| M-16 | Presentation mode | Toggle on/off | Preset applied, dashboard hidden; previous look **and** effects on/off state restored |
| M-17 | Emergency hide | Ctrl+Alt+Shift+H during effects + drawing + keystrokes | Everything vanishes instantly; dashboard hidden; second press restores |
| M-18 | Multi-monitor | 2+ monitors, mixed DPI; unplug/plug one | Overlay per monitor, correct alignment; rebuilt on display change; "cursor's monitor" mode works |
| M-19 | OBS | OBS Display Capture of each monitor | Overlays visible in capture; dashboard NOT visible (default); toggle the setting and re-check |
| M-20 | Shortcuts | Rebind several; try a conflict; try a combo owned by Windows | Conflict refused with message; red dot for unavailable keys |
| M-21 | Presets | Apply each built-in; save, apply, delete a user preset; try name `../x` | Look changes only; shortcuts untouched; bad name rejected |
| M-22 | Settings persistence | Change settings, kill via Task Manager, relaunch | Values restored (saved within ~0.6 s of the change) |
| M-23 | Corrupt settings | Replace `settings.json` with garbage | App starts with defaults, shows a notice, keeps `settings.json.corrupt` |
| M-24 | Portable mode | With `portable.flag`: run, change settings | Files only in `.\data`; no registry value; "Start with Windows" hidden |
| M-25 | Autostart (installed mode) | Toggle on/off; check `HKCU\...\Run` | Value created/removed; starts minimised after reboot |
| M-26 | Installer | Build with Inno Setup; install per-user; uninstall | No UAC prompt; shortcuts created; data kept on uninstall |
| M-27 | Offline proof | Block exe in Windows Firewall / watch Resource Monitor -> Network for an hour | Zero connection attempts |
| M-28 | Elevated windows | Open an admin PowerShell; click in it | Documented limit: no ripples there (UIPI); app does not crash |
| M-29 | Explorer restart | Kill/restart explorer.exe | Tray icon returns |
| M-30 | Sleep/lock/RDP | Lock, sleep, resume, RDP session switch | Overlays recover; hooks still work (they are refreshed each minute) |
| M-31 | Performance | 4K display, effects + spotlight; check Task Manager | Low CPU while idle (~0%); moderate while moving; UI stays responsive |
| M-32 | DPI | Move the dashboard between 100% and 150% monitors; change scaling live | Crisp text, correct layout, no clipped controls |
| M-33 | Dashboard | Visit all 8 pages; wheel-scroll; resize to minimum; dark/light | No overlaps/clipping; sliders drag smoothly; colour picker works; toasts show |
| M-35 | Idle hide | Set "Hide when idle" to 3 s; stop moving, wait; move again | Highlight fades out after 3 s (~0.6 s fade), reappears instantly on move/click; CPU drops to ~0 while hidden |
| M-36 | App icon | Look at Explorer, taskbar, tray, Alt+Tab, installer, Apps list | Ring/dot icon everywhere (not the generic exe icon) |
| M-34 | Long run | Run 8 h with effects enabled | No memory growth, no handle leaks |

## 3. Known assumptions to verify first (highest risk of behaving differently than designed)
1. Zoom lens: `BitBlt` without `CAPTUREBLT` excluding layered windows (M-07).
2. Draw mode hit-testing: per-pixel-alpha layered windows pass clicks through alpha-0 pixels; the code paints alpha 1 in draw mode to avoid this (M-08).
3. `UpdateLayeredWindowIndirect` with `prcDirty` updating only the dirty rectangle without artefacts (M-03..M-06).
4. GDI+ text and `DrawImage` behaviour at high DPI in the dashboard (M-32).
5. `SetWindowDisplayAffinity(WDA_EXCLUDEFROMCAPTURE)` result in your OBS capture method (M-19).

## 4. Bugs found and fixed during development (honest log)
* **Found by the stub-header type-check (v1.1):** `app.cpp` used `fx::` helpers without including `effects.hpp`; `fs::path::string()` was used to show paths in the dashboard (on Windows that is the ANSI code page, so profiles with non-ASCII names would show garbled paths) - now `wstring()`; `printf("%lX")` argument width for `DWORD`; a `LONG`->`int` narrowing in the monitor enumeration.
* Tests: `vk::F5` constant never existed (test typo), hotkey formatting canonical-order expectation - test fixed.
* Windows layer, found by manual code review (no compiler available): `s_.hotkeys.*(m).c_str()` operator-precedence bug;
  unqualified `PointF` would have resolved to the core's `pcs::PointF` instead of `Gdiplus::PointF` under `using namespace Gdiplus`;
  `DrawImage(bitmap, x, y)` would scale by DPI metadata - now given an explicit size; presentation mode did not restore the effects
  on/off switch; label ids (`Label##id`) were drawn verbatim; modal dialogs/hide calls were executed inside `WM_PAINT`
  (now deferred via `WM_PCS_ACTION`); a declared-but-undefined method removed.
* Audit tool false positives corrected (a variable named `bits`, a CMake comment naming forbidden libraries).
