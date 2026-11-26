# Build instructions

## Option 0 - build in the cloud (no local tools)
Push the project to GitHub; `.github/workflows/build.yml` runs on `windows-latest`: configure, build `Release|x64`, `ctest`,
privacy audit, **`PrivateCursorStudio.exe --selftest`**, portable ZIP, Inno Setup installer; artifacts are uploaded
(and attached to a Release when you push a `v*` tag). A Linux job additionally runs the core tests, audits and the
stub-header type-check.

## Option A - Windows, Visual Studio 2022 (recommended)
Easiest: double-click `install-build-tools.cmd` once (winget), then double-click `build.cmd`.
1. Install **Visual Studio 2022** (Community is fine) or **Build Tools 2022**, workload *Desktop development with C++*
   (includes the Windows SDK, which provides GDI+). Install **CMake 3.20+** (or use the copy bundled with VS).
2. Open *x64 Native Tools Command Prompt* / PowerShell in the project folder and run:
   ```
   .\build.ps1
   ```
   This configures, builds `Release|x64`, runs the unit tests (`ctest`), stages `dist\PrivateCursorStudio-1.2.0-portable\`
   (exe + `portable.flag` + docs) and creates the ZIP plus `dist\SHA256SUMS.txt`.
3. Optional installer: install **Inno Setup 6**, then `.\build.ps1 -Installer` (output `dist\PrivateCursorStudio-1.2.0-setup.exe`,
   per-user install, no admin required).

Manual equivalent:
```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```
The exe statically links the C++ runtime (`/MT`), so no Visual C++ Redistributable is needed on the target PC.

## Option B - cross-compile from Linux/macOS with MinGW-w64
```
sudo apt install mingw-w64 cmake zip
./build-mingw.sh
```
Produces `dist/PrivateCursorStudio-1.2.0-portable.zip`. (MinGW's GDI+ headers are slightly less polished than the
MSVC SDK; if you hit a header issue, use Option A.)

## Option C - verification only (any OS, no Windows needed)
```
./scripts/verify_all.sh         # unit tests (ASan+UBSan, -Werror), privacy audit, static check, Windows-layer type-check
./scripts/run_tests.sh          # core tests only (CXX=clang++ also works)
```

## Option D - Linux app
```
sudo apt install g++ pkg-config libx11-dev libxext-dev libcairo2-dev      # + cmake optional
sh scripts/build_linux.sh        # builds, runs --selftest, writes dist/*.deb and dist/*.tar.gz (+ SHA256SUMS-linux.txt)
```
With CMake: `cmake -S . -B build-lx && cmake --build build-lx && ctest --test-dir build-lx` (target `private-cursor-studio`).

## App icon
`resources/app.ico` (16-256 px) is embedded as resource 101 and used for the exe, taskbar, tray, dashboard and installer.
Regenerate with `python3 tools/make_icon.py` (needs Pillow).

## Running
* **Portable:** unzip anywhere, run `PrivateCursorStudio.exe`. Keep `portable.flag` beside it. Settings live in `.\data`.
  Delete `portable.flag` to switch to installed-style storage (`%APPDATA%\PrivateCursorStudio`).
* **Installed:** run the setup, or just run the exe without `portable.flag`.
* Command line: `--minimized` starts hidden in the tray (used by the optional "Start with Windows" entry).
* A second launch simply brings the running instance's dashboard to the front (single-instance mutex).

## Code signing (recommended before distributing)
Unsigned executables trigger SmartScreen warnings. Sign with your own certificate:
`signtool sign /fd SHA256 /tr <your-timestamp-server> /td SHA256 /a PrivateCursorStudio.exe`
(a timestamp server is only contacted by *signtool at build time*, never by the app).
