# Developer test (BUG-015): from the Load Game screen with Slot 1 highlighted
# (tools\repro_bug010.ps1 -Stage slot, check its screenshot first), load Slot 1
# and replay the user's route to their portrait room (docs\portrait_route.txt).
$g = 'E:\SteamLibrary\steamapps\common\LEGO Harry Potter'
$log = "$g\lhpvr.log"; $press = "$g\lhpvr_press"
$route = Get-Content "$PSScriptRoot\..\docs\portrait_route.txt" | Where-Object { $_ -match '^part' }
$p1 = ($route[0] -replace '^part1: ', ''); $p2 = ($route[1] -replace '^part2: ', '')
function Count-Lines([string]$pat) { (Select-String $log -Pattern $pat).Count }
function Wait-Lines([string]$pat, [int]$before, [int]$sec) {
    for ($t = 0; $t -lt $sec; $t++) { if ((Count-Lines $pat) -gt $before) { return $true }; Start-Sleep 1 }; $false }
# The game reads (and deletes) lhpvr_press at once, then plays it; callers wait out the playback themselves.
function Send([string]$s) { while (Test-Path $press) { Start-Sleep -Milliseconds 100 }; Set-Content $press -Encoding ascii -Value $s }
function Length-Of([string]$s) { ([regex]::Matches($s, ':(\d+)') | ForEach-Object { [int]$_.Groups[1].Value } | Measure-Object -Sum).Sum + 150 * ([regex]::Matches($s, ' ').Count) * [int](-not $s.StartsWith('nogap')) }
$n = Count-Lines 'the player has control'
Send 'a'; Start-Sleep 3; Send 'a'; Start-Sleep 28; Send 'a'
if (-not (Wait-Lines 'the player has control' $n 40)) { 'did not get control after loading'; exit 1 }
$n = Count-Lines 'cutscene over - back to play|the player has control'
Send $p1
Start-Sleep -Milliseconds ((Length-Of $p1) + 4000)
Send $p2
Start-Sleep -Milliseconds ((Length-Of $p2) + 3000)
Send 'a'
Start-Sleep 40
$last = (Select-String $log -Pattern 'the player has control|the game has control' | Select-Object -Last 1).Line
if ($last -match 'player has control') { 'in the portrait room' } else { 'no control after Continue Story'; exit 1 }
