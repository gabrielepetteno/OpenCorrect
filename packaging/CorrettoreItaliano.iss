; Experimental installer for a separate, administrator-protected test copy.
; The inherited installer and registration scripts remain disabled.
#ifndef SourceDir
  #define SourceDir "..\build\bin"
#endif

[Setup]
AppId={{F26B229F-268D-4D13-8F6B-113BB912852D}
AppName=Correttore Italiano (sperimentale)
AppVersion=0.1.0
AppPublisher=Correttore Italiano
DefaultDirName={autopf}\CorrettoreItaliano
UsePreviousAppDir=no
DisableDirPage=yes
DisableProgramGroupPage=yes
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
OutputDir=..\dist
OutputBaseFilename=CorrettoreItaliano-Experimental-Setup
UninstallDisplayName=Correttore Italiano (sperimentale)
WizardStyle=modern
Compression=lzma2
SolidCompression=yes
CloseApplications=no
RestartApplications=no

[Languages]
Name: "italian"; MessagesFile: "compiler:Languages\Italian.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Files]
Source: "{#SourceDir}\PredictiveInputTIP.dll"; DestDir: "{app}"; Flags: ignoreversion regserver uninsrestartdelete
Source: "{#SourceDir}\PredictiveInputTray.exe"; DestDir: "{app}"; Flags: ignoreversion uninsrestartdelete
Source: "{#SourceDir}\dictionaries\*"; DestDir: "{app}\dictionaries"; Flags: ignoreversion recursesubdirs
Source: "..\THIRD_PARTY_NOTICES.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\LICENSE"; DestDir: "{app}"; DestName: "LICENSE.txt"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\Correttore Italiano (sperimentale)"; Filename: "{app}\PredictiveInputTray.exe"

[Run]
Filename: "{app}\PredictiveInputTray.exe"; Description: "Avvia Correttore Italiano"; Flags: nowait postinstall skipifsilent unchecked

[Code]
const
  WM_CLOSE = $0010;

function InitializeSetup(): Boolean;
begin
  // Upgrades of a DLL already mapped into user processes need a dedicated,
  // tested migration. Refuse them instead of replacing a loaded service.
  Result := not DirExists(ExpandConstant('{autopf}\CorrettoreItaliano'));
  if not Result then
    MsgBox('Questa versione sperimentale non supporta ancora aggiornamenti sul posto.', mbError, MB_OK);
end;

procedure InitializeWizard();
begin
  // DisableDirPage alone does not prevent an explicit /DIR= override.
  WizardForm.DirEdit.Text := ExpandConstant('{autopf}\CorrettoreItaliano');
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  I: Integer;
  Tray: HWND;
begin
  if CurUninstallStep <> usUninstall then
    Exit;
  Tray := FindWindowByClassName('CorrettoreItalianoTrayWindow');
  if Tray = 0 then
    Exit;
  PostMessage(Tray, WM_CLOSE, 0, 0);
  for I := 1 to 30 do
  begin
    if FindWindowByClassName('CorrettoreItalianoTrayWindow') = 0 then
      Exit;
    Sleep(100);
  end;
  MsgBox('Chiudi Correttore Italiano prima di disinstallarlo.', mbError, MB_OK);
  Abort();
end;
