param(
    [Parameter(Mandatory = $true)][string]$FrequencyWords,
    [Parameter(Mandatory = $true)][string]$WikipediaCounts,
    [Parameter(Mandatory = $true)][string]$KnownForms
)

$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path (Join-Path $PSScriptRoot '../..')).Path
$dict = Join-Path $repo 'resources/dictionaries'
$scratch = Join-Path $repo 'build/italian-dictionary'
New-Item -ItemType Directory -Force -Path $scratch | Out-Null
$encoding = [Text.UTF8Encoding]::new($false)
$letters = '^[a-zàèéìòóù]+$'
$valid = [Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
foreach ($line in [IO.File]::ReadLines((Resolve-Path $WikipediaCounts).Path)) {
    if ($line -match '^([^ ]+) (\d+)$') {
        if ([long]$Matches[2] -lt 30) { break }
        $word = $Matches[1]
        if ($word -cmatch $letters) { [void]$valid.Add($word) }
    }
}
$seen = [Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
$writer = [IO.StreamWriter]::new((Join-Path $dict 'it_IT.txt'), $false, $encoding)
$count = 0
try {
    foreach ($line in [IO.File]::ReadLines((Resolve-Path $FrequencyWords).Path)) {
        if ($line -match '^([^ ]+) (\d+)$') {
            $word = $Matches[1]
            if ($word -cnotmatch $letters) { continue }
            if (($count -lt 49004 -or $valid.Contains($word)) -and $seen.Add($word)) {
                $writer.WriteLine($line)
                $count++
                if ($count -ge 120000) { break }
            }
        }
    }
} finally { $writer.Dispose() }

$knownInput = Join-Path $scratch 'known-counts.txt'
$writer = [IO.StreamWriter]::new($knownInput, $false, $encoding)
try {
    foreach ($word in [IO.File]::ReadLines((Resolve-Path $KnownForms).Path)) {
        if ($word -cmatch '^[a-zàèéìòóù]{2,40}$') { $writer.WriteLine("$word 1") }
    }
} finally { $writer.Dispose() }
& (Join-Path $repo 'scripts/make_word_counts.ps1') -Source $WikipediaCounts -Language it_IT
& (Join-Path $repo 'scripts/make_word_counts.ps1') -Source $knownInput -Language it_IT_known -MinCount 1
Write-Host "Built $count Italian frequency entries."
