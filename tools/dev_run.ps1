# Developer launch: install the current build, start the game windowed, load
# save Slot 1 and fast-forward through menus/cutscenes until gameplay, then
# drop back to normal speed. Uses the dev-only flags dev.input_inject and
# dev.fast_forward (never for headset play).
#
#   tools\dev_run.ps1                      # to gameplay, normal speed after
#   tools\dev_run.ps1 -Extra 'camera.debug_raise = 2'
#
# "Gameplay" = the camera pattern the log reports once the in-game HUD is up
# (>= 15 cameras per frame; cutscenes/menus use 5-10). Game build 660.
#   tools\dev_run.ps1 -DumpOnPattern       # also drop lhpvr_camdump whenever the camera pattern changes
param([string[]]$Extra = @(), [int]$TimeoutSec = 240, [double]$Speed = 8, [switch]$DumpOnPattern)
$ErrorActionPreference = 'Stop'
$game = 'E:\SteamLibrary\steamapps\common\LEGO Harry Potter'
$log = Join-Path $game 'lhpvr.log'
$ini = Join-Path $game 'lhpvr.ini'
$press = Join-Path $game 'lhpvr_press'

function Write-Ini([double]$scale) {
    $lines = @('render.force_windowed = true', 'dev.input_inject = true', 'dev.fast_forward = true',
               'diagnostics.log_level = debug', "dev.time_scale = $scale") + $Extra
    Set-Content $ini -Encoding ascii -Value ($lines -join "`n")
}

Get-Process LEGOHarryPotter -ErrorAction SilentlyContinue | Stop-Process
# Keep the player's own settings (table height/turn/scale live there): park
# them as lhpvr.ini.player; tools\end_dev.ps1 puts them back.
if ((Test-Path $ini) -and -not (Select-String -Path $ini -Pattern '^dev\.input_inject = true' -Quiet)) {
    Copy-Item $ini "$ini.player" -Force
}
Start-Sleep 3
$installOut = & powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot 'install.ps1')  # read it all: cutting the pipe short stops the copy
if ($LASTEXITCODE) { throw "install failed: $installOut" }
$installOut | Select-Object -First 2
Write-Ini $Speed
if (Test-Path $log) {
    # never delete a log: the player's last session may be in it (keep it like the mod does)
    $arch = Join-Path $game 'lhpvr-logs'
    New-Item -ItemType Directory -Force $arch | Out-Null
    $stamp = (Get-Item $log).LastWriteTime.ToString('yyyyMMdd-HHmmss')
    Move-Item $log (Join-Path $arch "game-$stamp.log") -Force
}
$start = Get-Date
Start-Process 'steam://rungameid/21130'

# wait for the mod to come up
while (-not ((Test-Path $log) -and (Select-String -Path $log -Pattern 'injection ready' -Quiet))) {
    if (((Get-Date) - $start).TotalSeconds -gt 90) { throw 'mod did not start within 90 s (see lhpvr.log)' }
    Start-Sleep 1
}

$reached = $false
$seenPatterns = 0
while (((Get-Date) - $start).TotalSeconds -lt $TimeoutSec) {
    $all = @(Select-String -Path $log -Pattern 'pattern now (\d+) BuildView calls/frame, (\d+) cameras')
    $last = $all | Select-Object -Last 1
    if ($DumpOnPattern -and $all.Count -gt $seenPatterns) {
        $seenPatterns = $all.Count
        Set-Content (Join-Path $game 'lhpvr_camdump') -Encoding ascii -Value 'x'
    }
    if ($last -and [int]$last.Matches[0].Groups[2].Value -ge 15) { $reached = $true; break }
    if (-not (Test-Path $press)) { Set-Content $press -Encoding ascii -Value 'a' }
    Start-Sleep 2
}
Write-Ini 1
if ($reached) {
    'IN GAMEPLAY after {0:N0} s' -f ((Get-Date) - $start).TotalSeconds
} else {
    "NOT in gameplay after $TimeoutSec s - check the game window"
    exit 1
}
