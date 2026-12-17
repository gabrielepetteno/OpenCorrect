# Run the real Inno callbacks on private fixtures. No COM writes, tray, shortcuts or elevation.
param(
    [string]$Bin = 'build/preview4/bin',
    [string]$Compiler = "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe"
)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$binPath = (Resolve-Path -LiteralPath $Bin).Path
$build = Join-Path $root 'build'
$probe = Join-Path $build ('upgrade-probe-' + [guid]::NewGuid().ToString('N'))
$null = New-Item -ItemType Directory -Path $probe
$target = Join-Path $probe 'app'
$source = [IO.File]::ReadAllText((Join-Path $root 'packaging/CorrettoreItaliano.iss'))
$code = $source.Substring($source.IndexOf('[Code]'))
$code = $code.Replace('{autopf}\CorrettoreItaliano','{src}\app').Replace('CorrettoreItalianoTrayWindow','UnusedProbeWindow-' + [guid]::NewGuid())
$code = $code.Replace('RegQueryStringValue(HKLM64, ','ProbeValue(').Replace('RegKeyExists(HKLM64, ','ProbeExists(')
$mock = @'
function ProbeExists(Key: String): Boolean;
begin
  Result := False;
end;

function ProbeValue(Key, Name: String; var Value: String): Boolean;
begin
  Value := ExpandConstant('{src}\app');
  Result := FileExists(Value + '\identity');
  if Key = ServerKey then Value := Value + '\PredictiveInputTIP.dll';
end;

'@
$code = $code.Replace('function ValidateTarget(', $mock + [Environment]::NewLine + 'function ValidateTarget(')
$files = $source.Substring($source.IndexOf('[Files]'),$source.IndexOf('[Icons]')-$source.IndexOf('[Files]'))
$files = $files.Replace('{#SourceDir}', $binPath).Replace('..\resources\', "$root\resources\").Replace('..\THIRD_PARTY_NOTICES.md', "$root\THIRD_PARTY_NOTICES.md").Replace('..\LICENSE', "$root\LICENSE").Replace(' regserver','').Replace(' uninsrestartdelete','')
$test = @'
[Setup]
AppName=OpenCorrect Fixture
AppVersion=1
DefaultDirName={src}\app
DisableDirPage=yes
UsePreviousAppDir=no
Uninstallable=no
CreateUninstallRegKey=no
PrivilegesRequired=lowest
CloseApplications=no
OutputDir=.
OutputBaseFilename=probe
Compression=none
'@
$spec = Join-Path $probe 'fixture.iss'
[IO.File]::WriteAllText($spec,($test + [Environment]::NewLine + $files + $code),[Text.UTF8Encoding]::new($true))
& $Compiler /Q $spec
if ($LASTEXITCODE) {throw 'Fixture compilation failed'}
function Invoke-Fixture([string]$name) {
    $log = Join-Path $probe "$name.log"
    $process = Start-Process -FilePath (Join-Path $probe 'probe.exe') -ArgumentList @('/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART','/SP-',('/LOG="' + $log + '"')) -WindowStyle Hidden -PassThru
    if (!$process.WaitForExit(45000)) {throw 'Fixture timeout'}
    Write-Host "$name exit=$($process.ExitCode)"
    if (Select-String -LiteralPath $log -Pattern 'Internal error:|Runtime error|OpenCorrect recovery required:') {
        throw "Installer script or recovery failure in $log"
    }
    return $process.ExitCode
}
Write-Host "Fixture $probe"
$dll = Join-Path $target 'PredictiveInputTIP.dll'
$tray = Join-Path $target 'PredictiveInputTray.exe'
$last = Join-Path $target 'LICENSE.txt'
$expected = (Get-FileHash (Join-Path $binPath 'PredictiveInputTIP.dll')).Hash
if ((Invoke-Fixture 'fresh') -ne 0 -or (Get-FileHash $dll).Hash -ne $expected) { throw 'Clean install failed' }
foreach ($name in 'unins000.dat','unins000.exe','keep-me') {
    [IO.File]::WriteAllText((Join-Path $target $name),'fixture')
}
[IO.File]::WriteAllText($dll,'earlier image')
$prior = (Get-FileHash $dll).Hash
if ((Invoke-Fixture 'unknown') -eq 0 -or (Get-FileHash $dll).Hash -ne $prior) { throw 'Foreign install accepted' }
[IO.File]::WriteAllText((Join-Path $target 'identity'),'fixture')
$oldTray = (Get-FileHash $tray).Hash
# Deny renames of the DLL after the tray has been moved. The preflight
# must restore the tray before returning the setup error.
$blockedDll = [IO.File]::Open($dll,'Open','Read','Read')
try { $result = Invoke-Fixture 'preflight' } finally { $blockedDll.Dispose() }
if ($result -ne 7 -or (Get-FileHash $dll).Hash -ne $prior -or (Get-FileHash $tray).Hash -ne $oldTray) {
    throw 'Preflight did not preserve the original installation'
}
$dict = Join-Path $target 'dictionaries\it_IT_contractions.txt'
[IO.File]::WriteAllText($dict,'earlier data')
$priorDict = (Get-FileHash $dict).Hash
$busy = [IO.File]::Open($last,'Open','Read','Read')
try { $result = Invoke-Fixture 'blocked' } finally { $busy.Dispose() }
if ($result -ne 5 -or (Get-FileHash $dict).Hash -ne $priorDict -or (Get-FileHash $dll).Hash -ne $prior -or (Get-FileHash $tray).Hash -ne $oldTray) {
    throw 'Failed rollback after a sharing violation'
}
$held = [IO.File]::Open($dll,'Open','Read',([IO.FileShare]::Read -bor [IO.FileShare]::Delete))
try {
    if ((Invoke-Fixture 'upgrade') -ne 0 -or (Get-FileHash $dll).Hash -ne $expected -or $held.ReadByte() -ne 101) {
        throw 'Live replacement failed'
    }
} finally { $held.Dispose() }
if (!(Test-Path -LiteralPath (Join-Path $target 'keep-me'))) {throw 'Unknown file lost'}
$backups = @(Get-ChildItem -LiteralPath $target -Directory -Filter 'previous-*' | Where-Object {Test-Path (Join-Path $_.FullName 'PredictiveInputTIP.dll.bak')})
if ($backups.Count -ne 1 -or (Get-FileHash (Join-Path $backups[0].FullName 'PredictiveInputTIP.dll.bak')).Hash -ne $prior) {
    throw 'Saved binary differs'
}
if ((Get-FileHash $dict).Hash -ne (Get-FileHash (Join-Path $root 'resources\dictionaries\it_IT_contractions.txt')).Hash -or
    (Get-FileHash (Join-Path $backups[0].FullName 'it_IT_contractions.txt.bak')).Hash -ne $priorDict) {
    throw 'Dictionary replacement or backup failed'
}
Write-Host 'PASS clean install, foreign target rejection, preflight refusal, binary and dictionary rollback, live replacement, retained backup'
$resolved = (Resolve-Path -LiteralPath $probe).Path
if ($resolved -eq $probe -and (Split-Path $resolved) -eq $build -and (Split-Path $resolved -Leaf) -match '^upgrade-probe-[a-f0-9]{32}$' -and
    !(Get-ChildItem -LiteralPath $resolved -Force -Recurse -Attributes ReparsePoint)) {
    Remove-Item -LiteralPath $resolved -Force -Recurse
}
