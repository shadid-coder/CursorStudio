# Security & privacy report - Private Cursor Studio 1.2.0

Scope: source review plus automated checks (`scripts/audit_privacy.py`, 22 rules, all passing; output in
`docs/reports/privacy_audit.txt`). **The Windows layer has not been compiled or executed yet** (see TESTING.md), so
runtime behaviour claims below are *design properties verified by static inspection*, not observed runtime results.

## 1. Requirements vs. implementation

| Requirement | How it is met | Evidence |
|---|---|---|
| Fully offline / no network | No socket, HTTP, DNS or download API is referenced; no networking library is linked; no URLs in code | audit rules 1-2 |
| No telemetry / analytics / tracking / cloud | No such code exists; the only outputs are local files | audit rules 1, 9 |
| No automatic updates | No updater; updating is a manual download | code review |
| No hidden processes | No `CreateProcess`/`system`/`popen`; one visible process with a tray icon | audit rule 3 |
| No unnecessary admin rights | Manifest `asInvoker`, `uiAccess=false`; no elevation/privilege APIs; per-user installer; HKCU only | audit rules 4, registry rules |
| Never capture/store/transmit passwords or sensitive keyboard input | See section 2 | unit tests (privacy_*) + audit rules 5-8 |
| Keystroke display disabled by default | `kvEnabled = false` in defaults | unit test `settings_defaults_are_privacy_safe`, audit rule |
| Application exclusions | Built-in list + user list (dashboard); case-insensitive match on exe name | unit tests `privacy_builtin_blocked_apps`, `privacy_user_excluded_apps_case_insensitive` |
| No text logging | `Log()` is never given key data; labels live in a small in-memory queue with a 1.8 s default lifetime | audit rule 8 |

## 2. Keystroke privacy design (defence in depth)

1. **Hook exists only when needed.** `WH_KEYBOARD_LL` is installed only while *Keystroke display* is on, the app is not
   in emergency-hide, and drawing mode is not active. It is removed on toggle-off, emergency hide, and exit.
2. **Filter before queue.** The hook callback runs `DescribeKey()` itself. A rejected key is discarded on the hook thread;
   raw key codes never cross to the UI thread, are never stored and never logged. Only a display label ("Ctrl+C") is queued.
3. **Default mode shows shortcuts only.** Plain typing (letters, digits, punctuation, Space, Enter, Backspace, Tab)
   is never shown. A property test sweeps all 256 virtual keys x 16 modifier combinations and asserts that no plain
   character label is ever produced in the default mode.
4. **Context blocks (apply in every mode):**
   * focused control has the `ES_PASSWORD` style (native password boxes);
   * foreground app is a known password manager / credential prompt / remote-desktop client / VPN / SSH client, or the
     process cannot be identified (unknown => treated as sensitive, including the lock screen);
   * foreground window title contains sign-in / password / payment / 2FA / vault wording (English plus several other languages);
   * user-excluded apps.
5. **Synthetic input ignored.** `LLKHF_INJECTED` events (password-manager auto-type, remote tools) are never displayed.
   IME composition (`VK_PROCESSKEY`, `VK_PACKET`) is ignored.
6. **AltGr safety.** Ctrl+Alt+character is treated as potentially typed text and not shown.
7. **Browsers.** Web-page password fields cannot be detected from outside the page. Browsers are paused for *typing* display
   by default (shortcuts like Ctrl+T still show). This is a documented residual risk if the user disables the pause.
8. **No persistence.** Labels are held in memory only, pruned after the display duration, cleared when the hook is removed.
9. The mouse hook receives **button events only**; cursor movement is polled with `GetCursorPos` at render time.
   `GetAsyncKeyState` is used solely to detect a lost mouse-button-up (audit rule 6).

## 3. Attack surface and hardening

| Surface | Mitigation |
|---|---|
| Settings/preset files (untrusted input) | 1 MiB cap; strict JSON parser with depth limit 48; every field type-checked and clamped; strings stripped of control chars and length-limited; invalid shortcuts reset. Corrupt files are quarantined to `settings.json.corrupt` and defaults used. Fuzz-style tests cover hostile values |
| Preset names | Whitelist (letters, digits, space, `-`, `_`), max 40 chars - blocks path traversal (`..`, `/`, `\`, `:`) and reserved names |
| Atomic persistence | Write to `.tmp`, flush, rename over the target; no partial files |
| Hook callbacks | Exceptions are caught; callback only filters and enqueues (bounded queue of 256); never blocks the UI |
| Memory safety | C++17 with RAII, no raw ownership; core compiled with `-Wall -Wextra -Wpedantic -Wshadow -Werror` and run under AddressSanitizer + UBSan |
| Binary hardening (build flags) | ASLR (`/DYNAMICBASE`, high-entropy VA), DEP (`/NXCOMPAT`), Control Flow Guard (`/guard:cf`), stack cookies (`/GS`) |
| Crash handler | Writes exception code + address + time only; no memory dump, no input data |
| Single instance | Named mutex; the second launch only asks the first to show its dashboard |
| Registry | Only `HKCU\Software\Microsoft\Windows\CurrentVersion\Run\PrivateCursorStudio`, only when the user enables "Start with Windows", never in portable mode |
| Screen reading | Zoom lens reads a small screen region with `BitBlt` into a local buffer while the lens is enabled; pixels are never stored or sent |
| Dashboard in recordings | `SetWindowDisplayAffinity(WDA_EXCLUDEFROMCAPTURE)` by default so configuration screens do not leak onto streams |
| Emergency hide | Hides overlays and dashboard immediately and asks the input thread to remove both hooks (takes effect within milliseconds); also blocks the dashboard from reopening until restored |

## 4. Files the app writes
`settings.json`, `settings.json.corrupt` (only after corruption), `%TEMP%\pcs_selftest.txt` (only if you run `PrivateCursorStudio.exe --selftest`; PASS/FAIL lines only), `presets\<name>.json`, `app.log` (rotated at 256 KiB;
start/stop, hotkey conflicts, hook/overlay failures), `crash.log`. Portable: `<exe folder>\data`. Installed:
`%APPDATA%\PrivateCursorStudio`. Delete the folder to remove everything. Uninstall keeps user data on purpose.

## 5. Residual risks and honest caveats
* **Not yet built or run on Windows** - the first Windows build may need small compile fixes; behaviour must be verified with
  the manual checklist (TESTING.md) before relying on it. The privacy design is unit-tested at the policy level; the hook
  plumbing around it is untested until run on Windows.
* Title/exe heuristics are best-effort. A custom app that draws its own password field (not an `Edit` control) and has a neutral
  title will not be recognised; keep *Shortcuts only* (default) for such apps or add them to the exclusion list.
* An unsigned binary will trigger SmartScreen; sign it with your own certificate (BUILD.md).
* Windows low-level hooks and layered windows are visible to security products as "input monitoring"/"overlay" behaviour;
  some anti-cheat systems dislike them. Avoid use while playing anti-cheat-protected games.
* No third-party code means no third-party supply-chain risk, but also no external security review has been performed.


## Addendum for 1.2.0

### Render engine thread (Windows)
* All mutable effect state lives on one thread; other threads communicate through a mutex-guarded mailbox (settings copy, bounded
  input-event queue of at most 512 entries, command list). The mouse/keyboard hook threads only push into that bounded queue, so a
  slow render can never block the system input pipeline (hook procedures stay microsecond-short).
* New quit paths (`Ctrl+Alt+Q`, `--quit`, Exit button) only post a message to the app's own hidden window / call its own shutdown.
  `--quit` sends `WM_APP+5` to a window of class `PCS_Main` - no IPC channel, no data transferred, no elevation.

### Linux (X11)
| Topic | Design |
|---|---|
| Network | None. Same audit rule as Windows (no sockets/HTTP symbols, no networking libs; links only libX11, libXext, libcairo, libc/libstdc++). |
| Privileges | Runs as the normal user; never needs root; no setuid, no capabilities. |
| Input | Global pointer position/buttons by *polling* `XQueryPointer`. Keyboard display (off by default) by *polling* `XQueryKeymap` (key-down state, not text); every key passes the shared `DescribeKey` privacy policy before anything is stored; plain typing is never shown in the default mode; password managers / sign-in / sensitive titles / browsers are blocked; **no** `XGrabKeyboard`, no XRecord/XInput raw capture, no synthetic events (audit-enforced). The app's own shortcuts use `XGrabKey` for those exact key combinations only. |
| App identification | Foreground app = `_NET_ACTIVE_WINDOW` -> `_NET_WM_PID` -> `/proc/<pid>/comm` (name only). If it cannot be identified, nothing is shown. |
| Child process | Exactly one, read-only: `xrandr --listmonitors` (geometry). Audit-enforced. |
| Files written | `app.log`, `settings.json`, `presets/`, a pid/lock file in `$XDG_RUNTIME_DIR`, and (only if you tick "Start with my desktop session") `~/.config/autostart/private-cursor-studio.desktop`. Nothing else. Overlay content is never saved. |
| Limits | A compositor-less X server cannot show transparent overlays: the app refuses (unless `--force`) instead of covering the screen. The X server itself can always see other clients' pointer position (X11 has no isolation) - this is a property of X11, not of this app. |
