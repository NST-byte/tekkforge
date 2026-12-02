; TEKKFORGE Windows-Installer (Inno Setup 6)
; Wird vom GitHub-Workflow gebaut:  ISCC.exe /DAppVersion=0.1.0 installer\tekkforge.iss
; Erwartet einen fertigen Release-Build in build\Tekkforge_artefacts\Release

#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif

#define AppName   "TEKKFORGE"
#define BuildDir  "..\build\Tekkforge_artefacts\Release"

[Setup]
AppId={{B7F1EF5F-298E-46F9-9091-C0ACF2C1D9DA}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher=TEKKFORGE
VersionInfoVersion={#AppVersion}
DefaultDirName={commonpf64}\{#AppName}
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableWelcomePage=no
OutputDir=Output
OutputBaseFilename={#AppName}-Setup-{#AppVersion}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
CloseApplications=yes
RestartApplications=no
UninstallDisplayName={#AppName} {#AppVersion}
UninstallDisplayIcon={uninstallexe}
ShowLanguageDialog=auto

[Languages]
Name: "german";  MessagesFile: "compiler:Languages\German.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[CustomMessages]
german.TypeFull=Komplett (VST3 + Standalone-App)
german.TypeCustom=Benutzerdefiniert
german.CompVst3=VST3-Plugin für FL Studio (nach C:\Program Files\Common Files\VST3)
german.CompStandalone=Standalone-App zum Testen ohne DAW
german.FLRunning=FL Studio läuft gerade.%n%nBitte FL Studio schließen und dann auf "Wiederholen" klicken.
english.TypeFull=Full (VST3 + standalone app)
english.TypeCustom=Custom
english.CompVst3=VST3 plugin for FL Studio (to C:\Program Files\Common Files\VST3)
english.CompStandalone=Standalone app for testing without a DAW
english.FLRunning=FL Studio is running.%n%nPlease close FL Studio and click "Retry".

[Messages]
german.FinishedLabel=TEKKFORGE ist installiert.%n%nIn FL Studio: Options > Manage plugins > "Find installed plugins" klicken. TEKKFORGE taucht danach unter Generators auf. Stern setzen, dann ist es im Channel Rack unter "Add" drin.
english.FinishedLabel=TEKKFORGE has been installed.%n%nIn FL Studio: Options > Manage plugins > click "Find installed plugins". TEKKFORGE then shows up under Generators.

[Types]
Name: "full";   Description: "{cm:TypeFull}"
Name: "custom"; Description: "{cm:TypeCustom}"; Flags: iscustom

[Components]
Name: "vst3";       Description: "{cm:CompVst3}";       Types: full custom; Flags: fixed
Name: "standalone"; Description: "{cm:CompStandalone}"; Types: full

[InstallDelete]
; Alte Version vorher komplett weg, damit keine Reste im Bundle liegen bleiben
Type: filesandordirs; Name: "{commoncf64}\VST3\TEKKFORGE.vst3"

[Files]
Source: "{#BuildDir}\VST3\TEKKFORGE.vst3\*"; DestDir: "{commoncf64}\VST3\TEKKFORGE.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#BuildDir}\Standalone\TEKKFORGE.exe"; DestDir: "{app}"; Components: standalone; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\{#AppName}"; Filename: "{app}\TEKKFORGE.exe"; Components: standalone

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\TEKKFORGE.vst3"
Type: dirifempty;     Name: "{app}"

[Code]
// Prüft per WMI, ob FL Studio läuft (sonst ist die .vst3 gesperrt)
function IsFLRunning(): Boolean;
var
  Locator, Service, Procs: Variant;
begin
  Result := False;
  try
    Locator := CreateOleObject('WbemScripting.SWbemLocator');
    Service := Locator.ConnectServer('.', 'root\CIMV2');
    Procs := Service.ExecQuery('SELECT ProcessId FROM Win32_Process WHERE Name = ''FL64.exe'' OR Name = ''FL.exe'' OR Name = ''FL64 (scaled).exe''');
    Result := (Procs.Count > 0);
  except
    Result := False;
  end;
end;

function WaitForFLClosed(): Boolean;
begin
  Result := True;
  while IsFLRunning() do
  begin
    if MsgBox(CustomMessage('FLRunning'), mbError, MB_RETRYCANCEL) = IDCANCEL then
    begin
      Result := False;
      Exit;
    end;
  end;
end;

function InitializeSetup(): Boolean;
begin
  Result := WaitForFLClosed();
end;

function InitializeUninstall(): Boolean;
begin
  Result := WaitForFLClosed();
end;
