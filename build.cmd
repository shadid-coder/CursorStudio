@echo off
rem Double-click to build Private Cursor Studio into a ready-to-run app (portable ZIP + installer if Inno Setup is present).
setlocal
cd /d "%~dp0"
echo.
echo  Private Cursor Studio - building the app...
echo.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0build.ps1" -Installer
if errorlevel 1 (
  echo.
  echo  Something failed or a check did not pass. Read the messages above.
  echo  (If a file already appeared in the dist folder, the app itself was built.)
  echo  If build tools are missing, double-click install-build-tools.cmd first.
  pause
  exit /b 1
)
echo.
echo  Done. Your app is in the "dist" folder.
start "" "%~dp0dist"
pause
