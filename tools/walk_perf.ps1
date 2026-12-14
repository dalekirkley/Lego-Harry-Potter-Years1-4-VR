# Developer test (stutter): in the portrait room, walk a fixed loop for
# $Seconds and print the stutter probe's 10 s summaries from that time.
param([int]$Seconds = 60)
$g = 'E:\SteamLibrary\steamapps\common\LEGO Harry Potter'
$log = "$g\lhpvr.log"; $press = "$g\lhpvr_press"
$start = (Get-Content $log).Count
$end = (Get-Date).AddSeconds($Seconds)
while ((Get-Date) -lt $end) {
    foreach ($s in 'lleft:2500', 'lup:2000', 'lright:2500', 'ldown:2000') {
        Set-Content $press -Encoding ascii -Value $s; Start-Sleep -Milliseconds 2700
    }
}
Get-Content $log | Select-Object -Skip $start | Where-Object { $_ -match 'hitch_probe: last|fps:|per frame: game' } | ForEach-Object { $_.Substring(13) }
