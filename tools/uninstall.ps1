# Remove the mod from the game folder and verify the game is back to stock.
# Deletes only the mod's own files, then checks every game file against the
# SHA-256 list taken from the untouched install (backups\stock-buildid-660).
param(
    [string]$GameDir = 'E:\SteamLibrary\steamapps\common\LEGO Harry Potter',
    [string]$Sums = "$PSScriptRoot\..\backups\stock-buildid-660\SHA256SUMS.txt",
    [switch]$KeepSettings
)
$ErrorActionPreference = 'Stop'
# The player's uninstaller does the removing (it also puts the game's own settings back).
$ini = Join-Path $GameDir 'lhpvr.ini'
$keep = if ($KeepSettings -and (Test-Path $ini)) { [IO.File]::ReadAllText($ini) }
& powershell -NoProfile -ExecutionPolicy Bypass -File "$PSScriptRoot\..\packaging\files\uninstall.ps1" -GameDir $GameDir -Yes
if ($LASTEXITCODE) { throw 'uninstall failed' }
if ($keep) { [IO.File]::WriteAllText($ini, $keep) }

$bad = 0
$expected = @{}
foreach ($line in Get-Content $Sums) {
    $hash, $name = $line.Trim() -split '\s+', 2
    if ($name) { $expected[$name] = $hash }
}
foreach ($name in $expected.Keys) {
    $p = Join-Path $GameDir $name
    if (-not (Test-Path $p)) { Write-Output "MISSING  $name"; $bad++; continue }
    if ((Get-FileHash $p -Algorithm SHA256).Hash -ne $expected[$name]) { Write-Output "CHANGED  $name"; $bad++ }
}
$extra = Get-ChildItem $GameDir -File | Where-Object { -not $expected.ContainsKey($_.Name) -and ($KeepSettings -eq $false -or $_.Name -ne 'lhpvr.ini') }
foreach ($e in $extra) { Write-Output "EXTRA    $($e.Name) (not part of the stock game)"; $bad++ }
if ($bad) { Write-Output "NOT STOCK: $bad problem(s). Steam > LEGO Harry Potter > Properties > Installed Files > Verify integrity will repair."; exit 1 }
Write-Output "Game folder is stock: all $($expected.Count) files match the original fingerprints."
