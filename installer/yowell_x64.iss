; YO WELL — Professional Vocal Studio (Windows 64-bit Installer)
; Requires Inno Setup 6+

#define MyAppName "YO WELL — Professional Vocal Studio"
#define MyAppShortName "YO WELL"
#define MyAppVersion "1.0.0"
#define MyAppPublisher "Yo Well Audio"
#define MyAppURL "https://yowellaudio.com"
#define BuildDir "..\build\x64\YoWellVocalStudio_artefacts\Release"

[Setup]
AppId={{8D4F5B21-7C39-4E81-A811-YOWELL640001}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher={#MyAppPublisher}
AppPublisherURL={#MyAppURL}
DefaultDirName={autopf}\Yo Well Audio\YO WELL
DefaultGroupName={#MyAppShortName}
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir=..\dist
OutputBaseFilename=YoWell_VocalStudio_v{#MyAppVersion}_Setup_x64
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern
CloseApplications=yes
RestartApplications=yes
LicenseFile=..\docs\LICENSES.md

[Languages]
Name: "french"; MessagesFile: "compiler:Languages\French.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Types]
Name: "full"; Description: "Installation complète (Standalone + VST3 x64)"
Name: "custom"; Description: "Installation personnalisée"; Flags: iscustom

[Components]
Name: "standalone"; Description: "Application Autonome (Standalone x64)"; Types: full custom
Name: "vst3"; Description: "Plugin VST3 (64 bits)"; Types: full custom

[Files]
Source: "{#BuildDir}\Standalone\YO WELL.exe"; DestDir: "{app}"; Components: standalone; Flags: ignoreversion
Source: "{#BuildDir}\VST3\YO WELL.vst3\*"; DestDir: "{commoncf64}\VST3\YO WELL.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "..\assets\i18n\*.json"; DestDir: "{app}\assets\i18n"; Components: standalone; Flags: ignoreversion
Source: "..\assets\i18n\*.json"; DestDir: "{commonappdata}\Yo Well Audio\YO WELL\assets\i18n"; Flags: ignoreversion

[Icons]
Name: "{group}\{#MyAppShortName}"; Filename: "{app}\YO WELL.exe"; Components: standalone
Name: "{autodesktop}\{#MyAppShortName}"; Filename: "{app}\YO WELL.exe"; Tasks: desktopicon; Components: standalone

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Components: standalone
