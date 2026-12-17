; Experimental installer for a separate, administrator-protected test copy.
; The inherited installer and registration scripts remain disabled.
#ifndef SourceDir
  #define SourceDir "..\build\bin"
#endif

[Setup]
AppId={{F26B229F-268D-4D13-8F6B-113BB912852D}
AppName=OpenCorrect (sperimentale)
AppVersion=2.0.0-preview.4
VersionInfoVersion=2.0.0.4
VersionInfoProductVersion=2.0.0.4
AppPublisher=OpenCorrect
DefaultDirName={autopf}\CorrettoreItaliano
UsePreviousAppDir=no
DisableDirPage=yes
DisableProgramGroupPage=yes
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
OutputDir=..\dist
OutputBaseFilename=OpenCorrect-2.0.0-preview.4-Windows-x64-Setup
UninstallDisplayName=OpenCorrect (sperimentale)
WizardStyle=modern
Compression=lzma2
SolidCompression=yes
CloseApplications=no
RestartApplications=no
SetupMutex=Global\OpenCorrectSetup
UninstallLogMode=append
AllowCancelDuringInstall=no

[Languages]
Name: "italian"; MessagesFile: "compiler:Languages\Italian.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Files]
Source: "{#SourceDir}\PredictiveInputTIP.dll"; DestDir: "{app}"; Flags: ignoreversion regserver uninsrestartdelete; Check: FreshInstall
Source: "{#SourceDir}\PredictiveInputTIP.dll"; DestDir: "{app}"; Flags: ignoreversion uninsrestartdelete; Check: Upgrading
Source: "{#SourceDir}\PredictiveInputTray.exe"; DestDir: "{app}"; Flags: ignoreversion uninsrestartdelete
; Only versioned distribution data. Never copy a local training output or profile.
Source: "..\resources\dictionaries\*"; Excludes: "it_IT_context.bin"; DestDir: "{app}\dictionaries"; Flags: ignoreversion
Source: "..\resources\dictionaries\it_IT_context.bin"; DestDir: "{app}\dictionaries"; Flags: ignoreversion
Source: "..\THIRD_PARTY_NOTICES.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\LICENSE"; DestDir: "{app}"; DestName: "LICENSE.txt"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\OpenCorrect (sperimentale)"; Filename: "{app}\PredictiveInputTray.exe"

[Run]
Filename: "{app}\PredictiveInputTray.exe"; Description: "Avvia OpenCorrect"; Flags: nowait postinstall skipifsilent unchecked; Check: FreshInstall
Filename: "{app}\PredictiveInputTray.exe"; Flags: nowait runasoriginaluser; Check: RestartTray

[Code]
const
  WM_CLOSE = $0010;

  UninstallKey = 'SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\{F26B229F-268D-4D13-8F6B-113BB912852D}_is1';
  ServerKey = 'SOFTWARE\Classes\CLSID\{F61965CB-3F6B-492B-85B0-EE0BE554E452}\InprocServer32';
var
  Existing, Finished, TrayWasRunning: Boolean;
  Saved: TStringList;
  BackupDir: String;

function Attributes(Path: String): LongWord;
  external 'GetFileAttributesW@kernel32.dll stdcall';

function Linked(Path: String): Boolean;
var
  Attr: LongWord;
begin
  Attr := Attributes(Path);
  Result := (Attr <> $FFFFFFFF) and ((Attr and FILE_ATTRIBUTE_REPARSE_POINT) <> 0);
end;

function Upgrading(): Boolean;
begin
  Result := Existing;
end;

function FreshInstall(): Boolean;
begin
  Result := not Existing;
end;

function RestartTray(): Boolean;
begin
  Result := Existing and TrayWasRunning;
end;

function ValidateTarget(Root: String): String;
var
  Location, Server, TrayFile: String;
  MS, LS: Cardinal;
begin
  Result := 'Percorso di installazione non valido. Nessun file modificato.';
  if CompareText(Root, ExpandConstant('{autopf}\CorrettoreItaliano')) <> 0 then Exit;
  if Linked(Root) or Linked(Root + '\dictionaries') then Exit;
  Existing := DirExists(Root);
  if not Existing then begin
    if RegKeyExists(HKLM64, UninstallKey) or RegKeyExists(HKLM64, ServerKey) then begin
      Result := 'Installazione incompleta. Verifica la cartella e la registrazione di OpenCorrect.';
      Exit;
    end;
    Result := '';
    Exit;
  end;

  // The original 0.1.0 entry can coexist with a more recent preview executable.
  Result := 'La cartella esistente non corrisponde a una copia verificata di OpenCorrect.';
  if not RegQueryStringValue(HKLM64, UninstallKey, 'InstallLocation', Location) then Exit;
  if CompareText(RemoveBackslashUnlessRoot(Location), Root) <> 0 then Exit;
  if not RegQueryStringValue(HKLM64, ServerKey, '', Server) then Exit;
  if CompareText(Server, Root + '\PredictiveInputTIP.dll') <> 0 then Exit;
  TrayFile := Root + '\PredictiveInputTray.exe';
  if not FileExists(Server) or Linked(Server) or Linked(TrayFile) or
     not FileExists(Root + '\unins000.dat') or Linked(Root + '\unins000.dat') or
     not FileExists(Root + '\unins000.exe') or Linked(Root + '\unins000.exe') then Exit;
  if not GetVersionNumbers(TrayFile, MS, LS) then Exit;
  if (MS > $00020000) or ((MS = $00020000) and (LS > 4)) then begin
    Result := 'La versione installata è più recente. Aggiornamento annullato.';
    Exit;
  end;
  Result := '';
end;

function StopTray(): Boolean;
var
  I: Integer;
  Tray: HWND;
begin
  Tray := FindWindowByClassName('CorrettoreItalianoTrayWindow');
  Result := Tray = 0;
  if Result then Exit;
  TrayWasRunning := True;
  PostMessage(Tray, WM_CLOSE, 0, 0);
  for I := 1 to 50 do begin
    Sleep(100);
    if FindWindowByClassName('CorrettoreItalianoTrayWindow') = 0 then begin
      Result := True;
      Exit;
    end;
  end;
end;

function PreserveFile(Target: String; MoveImage: Boolean): Boolean;
var
  Backup: String;
begin
  Result := False;
  if Linked(Target) or DirExists(Target) then Exit;
  if not FileExists(Target) then begin
    Result := True;
    Exit;
  end;
  Backup := BackupDir + '\' + ExtractFileName(Target) + '.bak';
  // A mapped DLL can be renamed while editors still use the old image.
  if MoveImage then
    Result := RenameFile(Target, Backup)
  else
    Result := FileCopy(Target, Backup, True);
  if Result then Saved.Add(Target)
  else Log('OpenCorrect could not preserve ' + Target);
end;

procedure RestorePrevious();
var
  I: Integer;
  Target, Backup: String;
begin
  for I := Saved.Count - 1 downto 0 do begin
    Target := Saved[I];
    Backup := BackupDir + '\' + ExtractFileName(Target) + '.bak';
    if FileExists(Target) then begin
      if GetSHA256OfFile(Target) = GetSHA256OfFile(Backup) then Continue;
      RenameFile(Target, Backup + '.failed');
    end;
    if not RenameFile(Backup, Target) then
      Log('OpenCorrect recovery required: ' + Backup);
  end;
  Saved.Clear;
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  Root: String;
begin
  Root := ExpandConstant('{app}');
  Result := ValidateTarget(Root);
  if (Result <> '') or not Existing then Exit;
  if not StopTray() then begin
    Result := 'Chiudi OpenCorrect dall''area di notifica e riprova.';
    Exit;
  end;
  Result := 'Impossibile creare la copia di ripristino.';
  BackupDir := Root + '\previous-' + GetDateTimeString('yyyymmdd-hhnnss-zzz', '-', '-');
  if not CreateDir(BackupDir) then Exit;
  if Saved = nil then Saved := TStringList.Create;
  Log('OpenCorrect backup: ' + BackupDir);
  Result := 'File in uso o non accessibile. Chiudi le applicazioni che usano OpenCorrect e riprova.';
  try
    if not PreserveFile(Root + '\LICENSE.txt', False) then Exit;
    if not PreserveFile(Root + '\THIRD_PARTY_NOTICES.md', False) then Exit;
    if not PreserveFile(Root + '\dictionaries\de_DE_abbreviations.txt', False) then Exit;
    if not PreserveFile(Root + '\dictionaries\de_DE_contractions.txt', False) then Exit;
    if not PreserveFile(Root + '\dictionaries\de_DE_counts.bin', False) then Exit;
    if not PreserveFile(Root + '\dictionaries\de_DE_names.txt', False) then Exit;
    if not PreserveFile(Root + '\dictionaries\de_DE_noun_markers.txt', False) then Exit;
    if not PreserveFile(Root + '\dictionaries\de_DE_s_stems.txt', False) then Exit;
    if not PreserveFile(Root + '\dictionaries\de_DE_shortcuts.txt', False) then Exit;
    if not PreserveFile(Root + '\dictionaries\de_DE.txt', False) then Exit;
    if not PreserveFile(Root + '\dictionaries\en_US_abbreviations.txt', False) then Exit;
    if not PreserveFile(Root + '\dictionaries\en_US_contractions.txt', False) then Exit;
    if not PreserveFile(Root + '\dictionaries\en_US_counts.bin', False) then Exit;
    if not PreserveFile(Root + '\dictionaries\en_US_names.txt', False) then Exit;
    if not PreserveFile(Root + '\dictionaries\en_US_shortcuts.txt', False) then Exit;
    if not PreserveFile(Root + '\dictionaries\en_US.txt', False) then Exit;
    if not PreserveFile(Root + '\dictionaries\es_ES_abbreviations.txt', False) then Exit;
    if not PreserveFile(Root + '\dictionaries\es_ES_contractions.txt', False) then Exit;
    if not PreserveFile(Root + '\dictionaries\es_ES_counts.bin', False) then Exit;
    if not PreserveFile(Root + '\dictionaries\es_ES_names.txt', False) then Exit;
    if not PreserveFile(Root + '\dictionaries\es_ES_shortcuts.txt', False) then Exit;
    if not PreserveFile(Root + '\dictionaries\es_ES.txt', False) then Exit;
    if not PreserveFile(Root + '\dictionaries\it_IT_abbreviations.txt', False) then Exit;
    if not PreserveFile(Root + '\dictionaries\it_IT_context.bin', False) then Exit;
    if not PreserveFile(Root + '\dictionaries\it_IT_contractions.txt', False) then Exit;
    if not PreserveFile(Root + '\dictionaries\it_IT_counts.bin', False) then Exit;
    if not PreserveFile(Root + '\dictionaries\it_IT_known_counts.bin', False) then Exit;
    if not PreserveFile(Root + '\dictionaries\it_IT_names.txt', False) then Exit;
    if not PreserveFile(Root + '\dictionaries\it_IT.txt', False) then Exit;
    if not PreserveFile(Root + '\PredictiveInputTray.exe', True) then Exit;
    if not PreserveFile(Root + '\PredictiveInputTIP.dll', True) then Exit;
    Result := '';
  finally
    if Result <> '' then RestorePrevious();
  end;
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep = ssPostInstall then Finished := True;
end;

procedure DeinitializeSetup();
var
  Code: Integer;
begin
  if Saved <> nil then begin
    if not Finished then RestorePrevious();
    Saved.Free;
  end;
  if TrayWasRunning and not Finished and
     (FindWindowByClassName('CorrettoreItalianoTrayWindow') = 0) then
    ExecAsOriginalUser(ExpandConstant('{autopf}\CorrettoreItaliano\PredictiveInputTray.exe'),
      '', '', SW_SHOWNORMAL, ewNoWait, Code);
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
  MsgBox('Chiudi OpenCorrect prima di disinstallarlo.', mbError, MB_OK);
  Abort();
end;
