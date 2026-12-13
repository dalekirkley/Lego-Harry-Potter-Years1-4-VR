# BUG-010 crash repro on the monitor (no headset), in three checked stages so
# the right save is always loaded (look at the screenshot after each stage):
#   tools\repro_bug010.ps1 -Stage start [-Extra 'key = value']  -> main menu
#   tools\repro_bug010.ps1 -Stage slot     -> Load Game screen, Slot 1 highlighted?
#   tools\repro_bug010.ps1 -Stage go       -> load Slot 1, play to the room, replay
#                                             the user's recorded route, report crash
param([ValidateSet('start', 'slot', 'go')][string]$Stage, [string[]]$Extra = @(),
      [string]$Shot = "$env:TEMP\lhpvr_repro.png", [int]$WaitAfterSec = 45)
$ErrorActionPreference = 'Stop'
$g = 'E:\SteamLibrary\steamapps\common\LEGO Harry Potter'
$log = "$g\lhpvr.log"
$press = "$g\lhpvr_press"
Add-Type -AssemblyName System.Drawing
function Save-Shot {
    Set-Content "$g\lhpvr_shot" -Encoding ascii -Value x; Start-Sleep 2
    $b = [Drawing.Bitmap]::new("$g\lhpvr_shot.bmp"); $t = [Drawing.Bitmap]::new($b, 480, 270); $t.Save($Shot); $b.Dispose(); $t.Dispose()
    "screenshot: $Shot"
}
function Send-Press([string]$s, [int]$ms) { Set-Content $press -Encoding ascii -Value $s; Start-Sleep -Milliseconds $ms }
switch ($Stage) {
    'start' {
        & "$PSScriptRoot\dev_run.ps1" -TimeoutSec 1 -Extra (@('input.stick_table_relative = false') + $Extra) | Out-Null
        Start-Sleep 8
        for ($i = 0; $i -lt 4; $i++) { Send-Press 'a' 6000 }
        Save-Shot
    }
    'slot' { Send-Press 'a' 4000; Send-Press 'left' 3000; Save-Shot }
    'go' {
        Send-Press 'a' 3000; Send-Press 'a' 5000   # select, confirm "Yes"
        $t0 = Get-Date
        while (((Get-Date) - $t0).TotalSeconds -lt 240 -and -not (Select-String $log -Pattern 'placed at \(-3.10' -Quiet)) {
            if (-not (Test-Path $press)) { Set-Content $press -Encoding ascii -Value 'a' }
            Start-Sleep 1
        }
        while (Test-Path $press) { Start-Sleep -Milliseconds 100 }
        Copy-Item "$PSScriptRoot\..\docs\bug010_route.txt" $press
        $end = (Get-Date).AddSeconds(25 + $WaitAfterSec)
        while ((Get-Date) -lt $end -and (Get-Process LEGOHarryPotter -ErrorAction SilentlyContinue)) { Start-Sleep 1 }
        if (Get-Process LEGOHarryPotter -ErrorAction SilentlyContinue) { 'RESULT: no crash' } else { 'RESULT: CRASHED' }
        Select-String $log -Pattern 'placed at|collision_guard: skip|crash: exception' | Select-Object -Last 4 | ForEach-Object { $_.Line }
    }
}
