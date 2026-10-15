# Copyright (c) 2026 Skitzelles - part of COOP Fallout (fork of F4Multiplayer). GPL-3.0-or-later; see LICENSE.
# Long-session check on a running test session: both players keep moving for -Minutes with the game clock
# sped up, and once a minute each game's health is written to evidence\soak.log.
param([int]$Minutes = 20, [int]$TimeScale = 600)
$t = $PSScriptRoot
$log = Join-Path (Split-Path $t -Parent) 'evidence\soak.log'
function Last($p, $c) { $o = & "$t\devctl.ps1" $p $c 2>&1 | Select-Object -Last 1; if ($o) { $o.ToString() } else { '' } }
"soak start $(Get-Date -Format s) minutes=$Minutes timescale=$TimeScale" | Set-Content $log
foreach ($p in 1, 2) { & "$t\devctl.ps1" $p "console set timescale to $TimeScale" | Out-Null }
$pids = Get-Content (Join-Path (Split-Path $t -Parent) 'backups\launcher-pids.txt') -ErrorAction SilentlyContinue
for ($m = 1; $m -le $Minutes; $m++) {
    # ~55 s of walking in a slow square, with a jump, a shot and a view turn now and then
    for ($k = 0; $k -lt 11; $k++) {
        $dirs = @(@(0, 30000), @(30000, 0), @(0, -30000), @(-30000, 0))
        foreach ($p in 1, 2) {
            $d = $dirs[($k + $p) % 4]
            $buttons = if ($k % 5 -eq 4) { '8000' } else { '0' }
            $rt = if ($k % 4 -eq 2) { 1 } else { 0 }
            & "$t\devctl.ps1" $p "pad $($d[0]) $($d[1]) 6000 0 0 $rt $buttons 4000" | Out-Null
        }
        Start-Sleep 5
    }
    $line = "min=$m"
    foreach ($p in 1, 2) {
        $alive = Last $p 'alive'
        $net = Last $p 'net status'
        $proc = Get-Process Fallout4 -ErrorAction SilentlyContinue | Sort-Object StartTime | Select-Object -Index ($p - 1)
        $pick = { param($rx) $x = [regex]::Match($net, $rx); if ($x.Success) { $x.Groups[1].Value } else { '?' } }
        $line += " | P$p alive=$alive mem={0}MB status={1} rtt={2} npcs={3} hour={4} days={5} hp={6}" -f `
            $(if ($proc) { [int]($proc.WorkingSet64 / 1MB) } else { 'GONE' }), (& $pick 'status=(\S+)'), (& $pick 'rtt=(\S+)'), (& $pick 'npcs: (owned=\d+ fast=\d+ mirrored=\d+)'), (& $pick 'hour=(\S+)'), (& $pick 'days=(\S+)'), (& $pick '\[\d hp=(\d+)')
    }
    $line | Add-Content $log
    if ((Get-Process Fallout4 -ErrorAction SilentlyContinue).Count -lt 2) { 'A GAME CLOSED' | Add-Content $log; break }
}
foreach ($p in 1, 2) { & "$t\devctl.ps1" $p 'console set timescale to 20' | Out-Null }
"soak end $(Get-Date -Format s)" | Add-Content $log
