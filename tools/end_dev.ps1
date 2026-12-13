# After developer runs: close the game, remove test trigger files and give the
# player back their own settings (saved by dev_run.ps1 as lhpvr.ini.player).
# Without a saved copy, only a developer lhpvr.ini is deleted; the player's is never touched.
$game = 'E:\SteamLibrary\steamapps\common\LEGO Harry Potter'
$ini = Join-Path $game 'lhpvr.ini'
Get-Process LEGOHarryPotter -ErrorAction SilentlyContinue | Stop-Process
Start-Sleep 4
foreach ($f in 'lhpvr_shot', 'lhpvr_shot.bmp', 'lhpvr_press', 'lhpvr_adjust', 'lhpvr_recenter') { Remove-Item (Join-Path $game $f) -ErrorAction SilentlyContinue }
# Only ever replace a developer ini: never touch the player's own file.
if (Test-Path "$ini.player") { Move-Item "$ini.player" $ini -Force; 'player settings restored' }
elseif ((Test-Path $ini) -and (Select-String -Path $ini -Pattern '^dev\.input_inject = true' -Quiet)) {
    Remove-Item $ini; 'developer settings removed (no player copy was parked) - the mod writes defaults'
}
else { 'player settings left as they are' }
