# After developer runs: close the game, remove test trigger files and give the
# player back their own settings (saved by dev_run.ps1 as lhpvr.ini.player).
# Without a saved copy, lhpvr.ini is deleted and the mod writes defaults.
$game = 'E:\SteamLibrary\steamapps\common\LEGO Harry Potter'
$ini = Join-Path $game 'lhpvr.ini'
Get-Process LEGOHarryPotter -ErrorAction SilentlyContinue | Stop-Process
Start-Sleep 4
foreach ($f in 'lhpvr_shot', 'lhpvr_shot.bmp', 'lhpvr_press', 'lhpvr_adjust', 'lhpvr_recenter') { Remove-Item (Join-Path $game $f) -ErrorAction SilentlyContinue }
if (Test-Path "$ini.player") { Move-Item "$ini.player" $ini -Force; 'player settings restored' }
else { Remove-Item $ini -ErrorAction SilentlyContinue; 'settings reset to defaults' }
