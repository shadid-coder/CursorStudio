@echo off
rem One-time setup of the BUILD tools via winget (Microsoft's package manager, built into Windows 10/11).
rem This downloads from Microsoft/Kitware/JRSoftware to your PC. The finished app itself never uses the network.
echo.
echo  This installs: Visual Studio 2022 Build Tools (C++), CMake, Inno Setup (for the installer).
echo  It may ask for administrator permission - that is only for installing build tools, not for the app.
echo.
pause
winget install -e --id Microsoft.VisualStudio.2022.BuildTools --override "--quiet --wait --norestart --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"
winget install -e --id Kitware.CMake
winget install -e --id JRSoftware.InnoSetup
echo.
echo  Finished. Close this window, open a NEW one, then double-click build.cmd
pause
