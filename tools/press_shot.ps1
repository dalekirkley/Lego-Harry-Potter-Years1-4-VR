# Developer test: send one press-script line to the test game (optional),
# wait, and save a small screenshot - look at it before the next press.
param([string]$Press = '', [int]$WaitMs = 3000, [string]$Shot = "$env:TEMP\lhpvr_step.png")
$g = 'E:\SteamLibrary\steamapps\common\LEGO Harry Potter'
Add-Type -AssemblyName System.Drawing
if ($Press) { Set-Content "$g\lhpvr_press" -Encoding ascii -Value $Press }
Start-Sleep -Milliseconds $WaitMs
Remove-Item "$g\lhpvr_shot.bmp" -ErrorAction SilentlyContinue
Set-Content "$g\lhpvr_shot" -Encoding ascii -Value x
for ($i = 0; $i -lt 40 -and -not (Test-Path "$g\lhpvr_shot.bmp"); $i++) { Start-Sleep -Milliseconds 250 }
Start-Sleep -Milliseconds 500
$b = [Drawing.Bitmap]::new("$g\lhpvr_shot.bmp"); $t = [Drawing.Bitmap]::new($b, 480, 270); $t.Save($Shot); $b.Dispose(); $t.Dispose()
"screenshot: $Shot"
