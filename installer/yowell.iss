; YO WELL — Smart Vocal Studio — Windows installer (Inno Setup 6)
; One installer for 32-bit and 64-bit Windows. On 64-bit Windows both plugins are installed, so
; YO WELL appears in 32-bit hosts (Cubase 5 32 bits) and in 64-bit hosts.
;
; Build: iscc installer\yowell.iss   (after installer\build_windows.ps1 has built x64 and x86)
;   needs dist\plugins\x64\YO WELL.vst3 and dist\plugins\x86\YO WELL.vst3 (single-file VST3)
;   and the standalone applications in build\x64 and build\x86.

#define MyAppName "YO WELL"
#define MyAppVersion "1.3.3"
#define MyAppPublisher "Yo Well Audio"
#define PluginFile "YO WELL.vst3"
#define Build64 "..\build\x64\YoWellVocalStudio_artefacts\Release"
#define Build32 "..\build\x86\YoWellVocalStudio_artefacts\Release"

[Setup]
AppId={{7F3B2C61-4A8E-4D2B-9C55-59574C4C3131}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppVerName={#MyAppName} {#MyAppVersion}
AppPublisher={#MyAppPublisher}
DefaultDirName={autopf}\Yo Well Audio\YO WELL
DefaultGroupName=YO WELL
DisableProgramGroupPage=yes
OutputDir=..\dist
OutputBaseFilename=YoWell_VocalStudio_v{#MyAppVersion}_Setup
Compression=lzma2/max
SolidCompression=yes
ArchitecturesAllowed=x86compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
WizardStyle=modern
; Cubase keeps the plugin open: let Windows offer to close it during an update
CloseApplications=yes
CloseApplicationsFilter=*.exe,*.dll,*.vst3
RestartApplications=no
LicenseFile=..\docs\LICENSES.md
InfoBeforeFile=readme-install.txt
UninstallDisplayName=YO WELL {#MyAppVersion} (VST3 32 et 64 bits)
VersionInfoVersion={#MyAppVersion}
; the visual of the plugin: icon of the installer file, pictures shown while installing, icon in "Apps"
SetupIconFile=..\assets\installer\yowell.ico
UninstallDisplayIcon={app}\yowell.ico
WizardImageFile=..\assets\installer\wizard_164.bmp,..\assets\installer\wizard_205.bmp,..\assets\installer\wizard_246.bmp,..\assets\installer\wizard_287.bmp,..\assets\installer\wizard_328.bmp,..\assets\installer\wizard_410.bmp
WizardSmallImageFile=..\assets\installer\small_55.bmp,..\assets\installer\small_64.bmp,..\assets\installer\small_69.bmp,..\assets\installer\small_83.bmp,..\assets\installer\small_92.bmp,..\assets\installer\small_110.bmp,..\assets\installer\small_119.bmp,..\assets\installer\small_138.bmp
WizardImageStretch=no
DisableWelcomePage=no

[Languages]
Name: "fr"; MessagesFile: "compiler:Languages\French.isl"
Name: "en"; MessagesFile: "compiler:Default.isl"

[Types]
Name: "full"; Description: "Installation complète (VST3 32 et 64 bits + application autonome)"
Name: "vst3"; Description: "Plugin VST3 seulement (32 et 64 bits)"
Name: "custom"; Description: "Personnalisée"; Flags: iscustom

[Components]
Name: "vst3"; Description: "Plugin VST3 32 et 64 bits (Cubase 5 et plus récents, FL Studio, Studio One, Reaper...)"; Types: full vst3 custom; Flags: fixed
Name: "standalone"; Description: "Application autonome YO WELL (sans logiciel de musique)"; Types: full

[InstallDelete]
; version 1.0 installed bundle folders that Cubase 5 cannot read: replace them by the single file
Type: filesandordirs; Name: "{commoncf32}\VST3\{#PluginFile}"
Type: filesandordirs; Name: "{commoncf64}\VST3\{#PluginFile}"; Check: Is64BitInstallMode

[Files]
Source: "..\assets\installer\yowell.ico"; DestDir: "{app}"; Flags: ignoreversion
; 64-bit VST3 -> C:\Program Files\Common Files\VST3 (64-bit hosts)
Source: "..\dist\plugins\x64\{#PluginFile}"; DestDir: "{commoncf64}\VST3"; Components: vst3; Check: Is64BitInstallMode; Flags: ignoreversion restartreplace
; 32-bit VST3 -> C:\Program Files (x86)\Common Files\VST3 (32-bit hosts such as Cubase 5 32 bits)
Source: "..\dist\plugins\x86\{#PluginFile}"; DestDir: "{commoncf32}\VST3"; Components: vst3; Flags: ignoreversion restartreplace
; standalone application (64-bit on 64-bit Windows, 32-bit otherwise)
Source: "{#Build64}\Standalone\YO WELL.exe"; DestDir: "{app}"; Components: standalone; Check: Is64BitInstallMode; Flags: ignoreversion
Source: "{#Build32}\Standalone\YO WELL.exe"; DestDir: "{app}"; Components: standalone; Check: not Is64BitInstallMode; Flags: ignoreversion
; translations (French by default, English, Arabic, Pulaar, Soninke, Wolof)
Source: "..\assets\i18n\*.json"; DestDir: "{commonappdata}\Yo Well Audio\YO WELL\assets\i18n"; Flags: ignoreversion
Source: "..\assets\i18n\*.json"; DestDir: "{app}\assets\i18n"; Components: standalone; Flags: ignoreversion
Source: "..\docs\GUIDE.md"; DestDir: "{app}"; DestName: "Guide YO WELL.txt"; Flags: ignoreversion
Source: "..\docs\LICENSES.md"; DestDir: "{app}"; DestName: "Licences.txt"; Flags: ignoreversion

[Icons]
Name: "{group}\YO WELL"; Filename: "{app}\YO WELL.exe"; Components: standalone
Name: "{group}\Guide YO WELL"; Filename: "{app}\Guide YO WELL.txt"
Name: "{group}\Désinstaller YO WELL"; Filename: "{uninstallexe}"
Name: "{autodesktop}\YO WELL"; Filename: "{app}\YO WELL.exe"; Tasks: desktopicon; Components: standalone

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Components: standalone; Flags: unchecked

[Run]
Filename: "{app}\Guide YO WELL.txt"; Description: "Lire le guide (Cubase 5 : où trouver YO WELL)"; Flags: postinstall shellexec skipifsilent unchecked

[Code]
// Cubase (or Nuendo) still running, seen or not: a Cubase blocked in the background keeps the plug-in file
// and prevents a new Cubase from opening until the computer restarts.
function HostStillRunning(): String;
var
  Locator, Wmi, List, Item: Variant;
begin
  Result := '';
  try
    Locator := CreateOleObject('WbemScripting.SWbemLocator');
    Wmi := Locator.ConnectServer('.', 'root\CIMV2');
    List := Wmi.ExecQuery('SELECT Name FROM Win32_Process WHERE Name LIKE ''Cubase%.exe'' OR Name LIKE ''Nuendo%.exe''');
    if List.Count > 0 then begin
      Item := List.ItemIndex(0);
      Result := Item.Name;
    end;
  except
    Result := '';
  end;
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  Host: String;
  Answer, Code: Integer;
begin
  Result := '';
  if WizardSilent() then Exit;
  Host := HostStillRunning();
  while Host <> '' do begin
    Answer := MsgBox(Host + ' est encore en marche.' + #13#10#13#10
      + 'S''il est ouvert : enregistrez votre projet, fermez-le, puis cliquez sur Non pour vérifier de nouveau.' + #13#10#13#10
      + 'S''il n''est plus visible à l''écran, il est resté bloqué en arrière-plan : cliquez sur Oui pour le terminer. '
      + 'Il pourra ensuite se rouvrir sans redémarrer l''ordinateur.', mbConfirmation, MB_YESNOCANCEL or MB_DEFBUTTON2);
    if Answer = IDCANCEL then begin
      Result := 'Installation arrêtée : ' + Host + ' est encore en marche.';
      Exit;
    end;
    if Answer = IDYES then begin
      Exec(ExpandConstant('{sys}\taskkill.exe'), '/F /IM "' + Host + '"', '', SW_HIDE, ewWaitUntilTerminated, Code);
      Sleep(1500);
    end;
    Host := HostStillRunning();
  end;
end;
