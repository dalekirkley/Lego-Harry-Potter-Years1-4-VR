# Install the mod into the game folder: copies our d3d9.dll next to the game
# exe, plus the 64-bit headset host (lhpvr-host.exe, Stage 2) when it is built.
# Never overwrites a d3d9.dll that isn't ours (another mod) - it stops instead.
param(
    [string]$GameDir = 'E:\SteamLibrary\steamapps\common\LEGO Harry Potter',
    [string]$Dll = "$PSScriptRoot\..\build\bin\Release\d3d9.dll",
    [string]$Host64 = "$PSScriptRoot\..\build-host\bin\Release\lhpvr-host.exe"
)
$ErrorActionPreference = 'Stop'
$target = Join-Path $GameDir 'd3d9.dll'
if (-not (Test-Path (Join-Path $GameDir 'LEGOHarryPotter.exe'))) { throw "Game not found in $GameDir" }
if (-not (Test-Path $Dll)) { throw "Mod not built: $Dll missing" }
if (Test-Path $target) {
    $ours = [Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($target)).Contains('LhpVr_GetStatus')
    if (-not $ours) { throw "A different d3d9.dll (another mod?) is already in the game folder. Not touching it." }
}
Copy-Item $Dll $target -Force
Write-Output "Installed: $target"
if (Test-Path $Host64) {
    # an old host may still be closing (it exits ~2 s after the game): wait for it
    Get-Process lhpvr-host -ErrorAction SilentlyContinue | ForEach-Object { $_.Kill(); $_.WaitForExit(5000) | Out-Null }
    $hostTarget = Join-Path $GameDir 'lhpvr-host.exe'
    Copy-Item $Host64 $hostTarget -Force
    if ((Get-Item $hostTarget).Length -ne (Get-Item $Host64).Length) { throw "Copying the headset host failed ($hostTarget)" }
    Write-Output "Installed: $(Join-Path $GameDir 'lhpvr-host.exe') (headset host)"
} else {
    Write-Output "Headset host not built ($Host64) - the game will run flat only."
}
Write-Output "Settings: $(Join-Path $GameDir 'lhpvr.ini') (created on first launch)"
Write-Output "Log:      $(Join-Path $GameDir 'lhpvr.log')  (headset host: lhpvr-logs\)"
