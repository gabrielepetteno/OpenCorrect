$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$file = Join-Path $repo 'packaging/CorrettoreItaliano.iss'
if (-not (Test-Path -LiteralPath $file)) {
    Write-Error 'FAIL: separate fork installer does not exist.'
}
$text = Get-Content -LiteralPath $file -Raw
$checks = @{
    'fork AppId' = '(?m)^AppId=\{\{F26B229F-268D-4D13-8F6B-113BB912852D\}\s*$'
    'protected Program Files location' = '(?m)^DefaultDirName=\{autopf\}\\CorrettoreItaliano\s*$'
    'admin installation' = '(?m)^PrivilegesRequired=admin\s*$'
    'fixed directory' = '(?m)^DisableDirPage=yes\s*$'
    'no previous install directory' = '(?m)^UsePreviousAppDir=no\s*$'
    'enforced install directory' = "WizardForm\.DirEdit\.Text\s*:=\s*ExpandConstant\('\{autopf\}\\CorrettoreItaliano'\)"
    'no unverified in-place update' = "function InitializeSetup\(\): Boolean;[\s\S]*?DirExists\(ExpandConstant\('\{autopf\}\\CorrettoreItaliano'\)\)"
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
Write-Host 'PASS: installer identity and protected-location checks.'
