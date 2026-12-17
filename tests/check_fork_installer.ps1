$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$file = Join-Path $repo 'packaging/CorrettoreItaliano.iss'
if (-not (Test-Path -LiteralPath $file)) {
    Write-Error 'FAIL: separate fork installer does not exist.'
}
$text = Get-Content -LiteralPath $file -Raw
$checks = @{
    'preview version' = '(?m)^AppVersion=2\.0\.0-preview\.4\s*$'
    'exclude local corpus model' = 'Excludes: "it_IT_context\.bin"'
    'fork AppId' = '(?m)^AppId=\{\{F26B229F-268D-4D13-8F6B-113BB912852D\}\s*$'
    'protected Program Files location' = '(?m)^DefaultDirName=\{autopf\}\\CorrettoreItaliano\s*$'
    'admin installation' = '(?m)^PrivilegesRequired=admin\s*$'
    'fixed directory' = '(?m)^DisableDirPage=yes\s*$'
    'no previous install directory' = '(?m)^UsePreviousAppDir=no\s*$'
    'enforced install directory' = "WizardForm\.DirEdit\.Text\s*:=\s*ExpandConstant\('\{autopf\}\\CorrettoreItaliano'\)"
    'verified upgrade path' = 'function PrepareToInstall[\s\S]*ValidateTarget\('
    'existing app identity' = 'RegQueryStringValue\(HKLM64, UninstallKey, ''InstallLocation'''
    'existing COM identity' = 'RegQueryStringValue\(HKLM64, ServerKey'
    'reject links' = 'FILE_ATTRIBUTE_REPARSE_POINT'
    'refuse downgrade' = 'GetVersionNumbers\(TrayFile'
    'keep previous uninstaller' = '(?m)^UninstallLogMode=append\s*$'
    'guard fresh registration' = 'regserver.*Check: FreshInstall'
    'preserve mapped DLL' = 'PredictiveInputTIP\.dll.*Check: Upgrading[\s\S]*RenameFile\(Target, Backup\)[\s\S]*PredictiveInputTIP\.dll'', True\)'
    'stop tray before updates' = 'if not StopTray\(\) then'
    'rollback on failure' = 'procedure DeinitializeSetup[\s\S]*RestorePrevious'
    'expanded destination' = 'Root := ExpandConstant\(''\{app\}''\)'
    'preflight rollback' = 'finally\s+if Result <> '''' then RestorePrevious'
    'serialized installers' = '(?m)^SetupMutex=Global\\OpenCorrectSetup'
    'no reboot replacement' = '(?i)\A(?![\s\S]*\brestartreplace\b)'
    'no profile writes' = '(?i)\A(?![\s\S]*(?:HKCU|\{localappdata\}|learned_words\.txt|PersonalV1))'
    'stop the fork tray on uninstall' = "FindWindowByClassName\('CorrettoreItalianoTrayWindow'\)"
    'uninstall hook' = 'procedure CurUninstallStepChanged\(CurUninstallStep: TUninstallStep\);'
    'registered service with uninstall' = '(?m)^Source: .*PredictiveInputTIP\.dll.*regserver.*uninsrestartdelete'
}
foreach ($key in $checks.Keys) {
    if ($text -notmatch $checks[$key]) { Write-Error "FAIL: missing installer property: $key" }
}
if ($text -match '(?i)TapCorrect Update|36ABD995-0287-4300-A3EF-2D60D7EECFA9|tapcorrect\.com') {
    Write-Error 'FAIL: installer refers to an upstream update channel or installation identity.'
}
foreach ($dict in Get-ChildItem (Join-Path $repo 'resources/dictionaries') -File) {
    if (!$text.Contains("PreserveFile(Root + '\dictionaries\$($dict.Name)', False)")) {
        throw "Missing upgrade protection for $($dict.Name)"
    }
}
$model = Join-Path $repo 'resources/dictionaries/it_IT_context.bin'
if (!(Test-Path $model) -or (Get-FileHash $model).Hash -ne 'A2DE805D29AD3327521BA7556F39F298152ADBBB2B5761B9300B467DBCE28FBE') {
    throw 'Missing or unrecognized public Italian model.'
}
if ($text -notmatch 'Source: "\.\.\\resources\\dictionaries\\it_IT_context\.bin"; DestDir: "\{app\}\\dictionaries"') {
    throw 'Only the reviewed public model should ship.'
}
$tray = Get-Content -LiteralPath (Join-Path $repo 'src/tray/main.cpp') -Raw
if ($tray -match 'https://tapcorrect\.com/' -or $tray -notmatch 'github.com/gabrielepetteno/OpenCorrect') {
    throw 'The tray must open the fork guide.'
}
$workflow = Get-Content -LiteralPath (Join-Path $repo '.github/workflows/build.yml') -Raw
if ($workflow -match 'scripts[\\/]package\.ps1|scripts[\\/]installer\.ps1|TapCorrect-Setup') {
    throw 'Build workflow still calls the disabled upstream packaging path.'
}
if ($workflow -notmatch 'check_fork_installer.ps1' -or $workflow -notmatch 'OpenCorrect.Settings.dll --check') {
    throw 'Build workflow does not cover the fork installer checks and isolated panel.'
}
Write-Host 'PASS: installer identity, protected location and fork build workflow.'
