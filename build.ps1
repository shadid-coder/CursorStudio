<#
 Private Cursor Studio - one-command Windows build ("make it an app").
   .\build.ps1              Release build -> unit tests -> audits -> app self-test -> portable ZIP
   .\build.ps1 -Installer   ...and the Setup.exe installer if Inno Setup 6 is installed
 Needs Visual Studio 2022/2026 or Build Tools (C++ workload) and CMake (the one bundled with VS works). Nothing else.
#>
param([string]$Config = "Release", [switch]$Installer, [switch]$SkipSelfTest)
$ErrorActionPreference = "Stop"
Set-Location $PSScriptRoot
$version = "1.2.0"
$name = "PrivateCursorStudio-$version-portable"
$problems = @()   # non-fatal check failures: the app is still packaged, but the script ends with an error so nothing is hidden

function Find-VsCMake {
  $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
  if (-not (Test-Path $vswhere)) { return $null }
  $path = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
  if (-not $path) { return $null }
  $cm = Join-Path $path "Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin"
  if (Test-Path (Join-Path $cm "cmake.exe")) { return $cm }
  return $null
}

Write-Host "== checking tools =="
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$hasVs = (Test-Path $vswhere) -and [bool](& $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath)
if (-not $hasVs) { throw "Visual Studio / Build Tools with the 'Desktop development with C++' workload was not found. Run install-build-tools.cmd first." }
if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) {
  $cm = Find-VsCMake
  if ($cm) { $env:PATH = "$cm;$env:PATH" } else { throw "CMake not found. Run install-build-tools.cmd (installs CMake) and open a new window." }
}

Write-Host "== configure =="
# Pick the Visual Studio generator that matches the installed version (2022 = 17, 2026 = 18); otherwise let CMake choose.
$vsVersion = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationVersion
$major = 0
if ($vsVersion) { $major = [int]($vsVersion.Split('.')[0]) }
$generator = switch ($major) { 17 { "Visual Studio 17 2022" } 18 { "Visual Studio 18 2026" } default { $null } }
Write-Host "Visual Studio $vsVersion detected; generator: $(if ($generator) { $generator } else { 'CMake default' })"
$configured = $false
if ($generator) {
  cmake -S . -B build -G $generator -A x64
  $configured = ($LASTEXITCODE -eq 0)
  if (-not $configured) { Write-Warning "Generator '$generator' failed; retrying with CMake's default."; Remove-Item -Recurse -Force build -ErrorAction SilentlyContinue }
}
if (-not $configured) {
  cmake -S . -B build -A x64
  if ($LASTEXITCODE -ne 0) { throw "CMake configure failed (see messages above)" }
}
Write-Host "== build ($Config) =="
cmake --build build --config $Config --parallel
if ($LASTEXITCODE -ne 0) { throw "Build failed" }
Write-Host "== unit tests =="
ctest --test-dir build -C $Config --output-on-failure
if ($LASTEXITCODE -ne 0) { throw "Unit tests failed" }

$exe = Get-ChildItem -Recurse build -Filter PrivateCursorStudio.exe | Sort-Object LastWriteTime -Descending | Select-Object -First 1
if (-not $exe) { throw "PrivateCursorStudio.exe was not produced" }

if (Get-Command python -ErrorAction SilentlyContinue) {
  Write-Host "== privacy audit =="
  python scripts\audit_privacy.py
  if ($LASTEXITCODE -ne 0) { $problems += "Privacy audit reported failures (see log above)" }
} else { Write-Warning "Python not found - skipped scripts\audit_privacy.py (optional)." }

if (-not $SkipSelfTest) {
  Write-Host "== app self-test (creates a transparent overlay for a moment) =="
  $p = Start-Process -FilePath $exe.FullName -ArgumentList "--selftest" -Wait -PassThru
  $report = Join-Path $env:TEMP "pcs_selftest.txt"
  if (Test-Path $report) { Get-Content $report }
  if ($p.ExitCode -ne 0) { $problems += "App self-test FAILED (exit code $($p.ExitCode)); report printed above" }
}

Write-Host "== stage portable app =="
$stage = Join-Path "dist" $name
Remove-Item -Recurse -Force $stage -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force $stage | Out-Null
Copy-Item $exe.FullName $stage
Set-Content -Path (Join-Path $stage "portable.flag") -Value "Presence of this file enables portable mode: all data is stored in .\data and nothing is written to the registry."
Copy-Item README.md, LICENSE -Destination $stage
Copy-Item docs\SECURITY.md, docs\PRIVACY_SUMMARY.txt -Destination $stage -ErrorAction SilentlyContinue
$zip = "dist\$name.zip"
Remove-Item $zip -ErrorAction SilentlyContinue
Compress-Archive -Path "$stage\*" -DestinationPath $zip
Write-Host "Portable app : $zip"

if ($Installer) {
  $iscc = @("${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe", "${env:ProgramFiles}\Inno Setup 6\ISCC.exe", "${env:LOCALAPPDATA}\Programs\Inno Setup 6\ISCC.exe") |
          Where-Object { Test-Path $_ } | Select-Object -First 1
  if (-not $iscc) { Write-Warning "Inno Setup 6 not found; skipping installer (install-build-tools.cmd installs it)." }
  else {
    & $iscc "/DAppVersion=$version" "/DExePath=$($exe.FullName)" installer\PrivateCursorStudio.iss
    if ($LASTEXITCODE -ne 0) { $problems += "Installer build failed (the portable ZIP is still available)" }
    else { Write-Host "Installer    : dist\PrivateCursorStudio-$version-setup.exe" }
  }
}
Get-ChildItem dist -File | Where-Object { $_.Extension -in ".zip", ".exe" } |
  ForEach-Object { "$((Get-FileHash $_.FullName -Algorithm SHA256).Hash.ToLower())  $($_.Name)" } | Set-Content "dist\SHA256SUMS.txt"
Write-Host "Checksums    : dist\SHA256SUMS.txt"
if ($problems.Count -gt 0) {
  Write-Host ""
  Write-Host "==== ATTENTION: the app was built, but these checks did not pass ===="
  $problems | ForEach-Object { Write-Warning $_ }
  exit 1
}
Write-Host "ALL STEPS PASSED"
