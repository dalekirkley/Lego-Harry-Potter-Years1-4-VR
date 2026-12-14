# Developer test (BUG-015): from the Load Game screen with Slot 1 highlighted
# (tools\repro_bug010.ps1 -Stage slot, check its screenshot first), load Slot 1
# and go through the Continue Story door next to the start spot into the
# portrait room (the user's shortcut: the door is right there).
$g = 'E:\SteamLibrary\steamapps\common\LEGO Harry Potter'
$log = "$g\lhpvr.log"; $press = "$g\lhpvr_press"
function Count-Lines([string]$pat) { (Select-String $log -Pattern $pat).Count }
function Wait-Lines([string]$pat, [int]$before, [int]$sec) {
    for ($t = 0; $t -lt $sec; $t++) { if ((Count-Lines $pat) -gt $before) { return $true }; Start-Sleep 1 }; $false }
# The game reads (and deletes) lhpvr_press at once, then plays it.
function Send([string]$s, [int]$ms) { Set-Content $press -Encoding ascii -Value $s; Start-Sleep -Milliseconds $ms }
$n = Count-Lines 'the player has control'
Send 'a' 3000; Send 'a' 28000; Send 'a' 1000
if (-not (Wait-Lines 'the player has control' $n 40)) { 'did not get control after loading'; exit 1 }
Start-Sleep 3
# The progress panel at the start spot takes a few tries to give way:
# B closes it, walking up goes into the Continue Story door (-> its menu).
for ($i = 0; $i -lt 3; $i++) { Send 'b' 2000; Send 'lup:1500' 3500 }
$n = Count-Lines 'the player has control'
Send 'a' 1000          # Continue Story
if (Wait-Lines 'the player has control' $n 60) { Start-Sleep 4; 'in the portrait room' } else { 'no control after Continue Story'; exit 1 }
