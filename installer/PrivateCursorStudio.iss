; Inno Setup 6 script. Build with:  ISCC /DAppVersion=1.2.0 /DExePath=C:\path\PrivateCursorStudio.exe installer\PrivateCursorStudio.iss
#ifndef AppVersion
  #define AppVersion "1.2.0"
#endif
#ifndef ExePath
  #define ExePath "..\build\Release\PrivateCursorStudio.exe"
#endif

[Setup]
AppId={{6B0B2F3A-52C1-4E0E-9C55-7D1D0A6F3B11}
AppName=Private Cursor Studio
AppVersion={#AppVersion}
AppPublisher=Private Cursor Studio
DefaultDirName={autopf}\Private Cursor Studio
DefaultGroupName=Private Cursor Studio
; Per-user install by default: no administrator rights needed. The user may choose "all users" and then be prompted.
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
OutputDir=..\dist
OutputBaseFilename=PrivateCursorStudio-{#AppVersion}-setup
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
WizardStyle=modern
UninstallDisplayIcon={app}\PrivateCursorStudio.exe
SetupIconFile=..\resources\app.ico
DisableProgramGroupPage=yes

[Files]
Source: "{#ExePath}"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\README.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\LICENSE"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\docs\SECURITY.md"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\Private Cursor Studio"; Filename: "{app}\PrivateCursorStudio.exe"
Name: "{autodesktop}\Private Cursor Studio"; Filename: "{app}\PrivateCursorStudio.exe"; Tasks: desktopicon

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; Flags: unchecked

[Run]
Filename: "{app}\PrivateCursorStudio.exe"; Description: "Launch Private Cursor Studio"; Flags: nowait postinstall skipifsilent

; No startup entry is created by the installer. "Start with Windows" is an opt-in switch inside the app.
; The installer is never marked as requiring a network connection and downloads nothing.
; User data in %APPDATA%\PrivateCursorStudio is intentionally kept on uninstall (delete it manually for a full wipe).
