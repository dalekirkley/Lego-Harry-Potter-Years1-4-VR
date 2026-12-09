# Install the mod into the game folder: copies our d3d9.dll next to the game exe.
# Never overwrites a d3d9.dll that isn't ours (another mod) - it stops instead.
param(
    [string]$GameDir = 'E:\SteamLibrary\steamapps\common\LEGO Harry Potter',
    [string]$Dll = "$PSScriptRoot\..\build\bin\Release\d3d9.dll"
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
Write-Output "Settings: $(Join-Path $GameDir 'lhpvr.ini') (created on first launch)"
Write-Output "Log:      $(Join-Path $GameDir 'lhpvr.log')"
