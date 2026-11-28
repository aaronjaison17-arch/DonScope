; DonScope installer (Inno Setup 6)
; Build with: ISCC.exe /DMyAppVer=1.0.0 installer\DonScope.iss
; StageDir defaults to the portable staging folder produced by package.bat.

#ifndef MyAppVer
#define MyAppVer "1.0.0"
#endif
#ifndef StageDir
#define StageDir "..\dist\DonScope"
#endif

#define MyAppName "DonScope"
#define MyAppNameFull "DonScope - Custom Crosshair Overlay"
#define MyAppPublisher "DonScope"
#define MyAppExeName "DonScope.exe"

[Setup]
AppId={{E111EF95-A6E1-4CA9-BCCF-93D73466EAFC}
AppName={#MyAppName}
AppVersion={#MyAppVer}
AppVerName={#MyAppNameFull} {#MyAppVer}
AppPublisher={#MyAppPublisher}
DefaultDirName={autopf}\{#MyAppName}
DefaultGroupName={#MyAppName}
DisableProgramGroupPage=yes
OutputDir=..\dist
OutputBaseFilename=DonScope-{#MyAppVer}-setup
SetupIconFile=..\src\DonScope.ico
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
LicenseFile=..\LICENSE.txt
PrivilegesRequired=admin
UninstallDisplayIcon={app}\{#MyAppExeName}

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"

[Files]
Source: "{#StageDir}\{#MyAppExeName}"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#StageDir}\settings_bg.png"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#StageDir}\LICENSE.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#StageDir}\README.md"; DestDir: "{app}"; Flags: ignoreversion isreadme

[Icons]
Name: "{group}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#MyAppExeName}"; Description: "{cm:LaunchProgram,{#MyAppName}}"; Flags: nowait postinstall skipifsilent