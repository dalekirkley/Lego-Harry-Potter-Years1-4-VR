# BUG-019 A/B test: switches a setting ($Key = $Value, then back to its default) every $Seconds while the
# player plays (the mod reads lhpvr.ini live). Ends with the panel on.
param([int]$Seconds = 30, [int]$Rounds = 6, [string]$Key = 'hud.panel', [string]$Value = 'false')
$ini = 'E:\SteamLibrary\steamapps\common\LEGO Harry Potter\lhpvr.ini'
function Set-Panel([bool]$off) {
    $c = @(Get-Content $ini | Where-Object { $_ -notmatch ('^\s*' + [regex]::Escape($Key) + '\s*=') })
    if ($off) { $c += "$Key = $Value" }
    Set-Content $ini -Encoding ascii -Value $c
    Write-Output ("{0:HH:mm:ss} {2} {1}" -f (Get-Date), $(if ($off) { "= $Value" } else { '(default)' }), $Key)
}
for ($i = 0; $i -lt $Rounds; $i++) {
    Set-Panel $true;  Start-Sleep $Seconds
    Set-Panel $false; Start-Sleep $Seconds
}
Set-Panel $false
