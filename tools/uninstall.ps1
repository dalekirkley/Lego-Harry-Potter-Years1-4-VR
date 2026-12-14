# Remove the mod from the game folder and verify the game is back to stock.
# Deletes only the mod's own files, then checks every game file against the
# SHA-256 list taken from the untouched install (backups\stock-buildid-660).
param(
    [string]$GameDir = 'E:\SteamLibrary\steamapps\common\LEGO Harry Potter',
    [string]$Sums = "$PSScriptRoot\..\backups\stock-buildid-660\SHA256SUMS.txt",
    [switch]$KeepSettings
)
$ErrorActionPreference = 'Stop'
$modFiles = @('d3d9.dll', 'lhpvr-host.exe', 'lhpvr.log', 'lhpvr_safe_mode', 'lhpvr_safe_mode.txt', 'lhpvr_shot.bmp', 'lhpvr_shot2.bmp', 'lhpvr-message.bmp', 'lhpvr-eye-size.txt', 'lhpvr-ss.txt', 'lhpvr-eyestep.txt')
if (-not $KeepSettings) { $modFiles += 'lhpvr.ini' }
Get-Process lhpvr-host -ErrorAction SilentlyContinue | Stop-Process -Force
foreach ($f in $modFiles) {
    $p = Join-Path $GameDir $f
    if (Test-Path $p) { Remove-Item $p -Force; Write-Output "removed $f" }
}
$logs = Join-Path $GameDir 'lhpvr-logs'
if (Test-Path $logs) { Remove-Item $logs -Recurse -Force; Write-Output 'removed lhpvr-logs\' }
$dump = Join-Path $GameDir 'lhpvr-texdump'
if (Test-Path $dump) { Remove-Item $dump -Recurse -Force; Write-Output 'removed lhpvr-texdump\' }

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
