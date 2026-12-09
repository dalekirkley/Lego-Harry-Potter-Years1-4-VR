# Copy the game's save games + settings into backups\saves\<timestamp>\.
# Run before any stage that hooks the camera, player or input.
# Restore: close the game, copy the folder's contents back over
# %APPDATA%\WB Games\LEGO® Harry Potter™\ (SavedGames\ and pcconfig.txt).
param([string]$Label = '')
$ErrorActionPreference = 'Stop'
$src = Get-ChildItem "$env:APPDATA\WB Games" -Directory | Where-Object { $_.Name -like 'LEGO*Harry Potter*' } | Select-Object -First 1
if (-not $src) { throw 'Game save folder not found under %APPDATA%\WB Games' }
$stamp = Get-Date -Format 'yyyy-MM-dd_HHmmss'
if ($Label) { $stamp += "_$Label" }
$dst = Join-Path "$PSScriptRoot\..\backups\saves" $stamp
New-Item -ItemType Directory -Force $dst | Out-Null
if (Test-Path "$($src.FullName)\SavedGames") { Copy-Item "$($src.FullName)\SavedGames" $dst -Recurse }
Copy-Item "$($src.FullName)\pcconfig.txt" $dst -ErrorAction SilentlyContinue
$n = (Get-ChildItem $dst -Recurse -File).Count
Write-Output "Backed up $n file(s) to $((Resolve-Path $dst).Path)"
