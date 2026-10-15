# Copyright (c) 2026 Skitzelles - part of COOP Fallout (fork of F4Multiplayer). GPL-3.0-or-later; see LICENSE.
# Performance of both games running together: frame rate and its steadiness, CPU, memory, GPU,
# and the network figures the plugin keeps. Needs a running session with both players in the world.
#   Test-Perf.ps1 [-Seconds 60] [-Combat]      -Combat: spawns enemies around both players first
param([int]$Seconds = 60, [switch]$Combat, [string]$Log)
. "$PSScriptRoot\TestLib.ps1"
Sturdy
$label = if ($Combat) { 'in combat' } else { 'exploring' }
if ($Combat) {
    foreach ($p in 1, 2) { DevAll $p @('console tgm') }
    foreach ($k in 1..3) { Dev 1 'spawn 001D475F 400' | Out-Null; Dev 2 'spawn 0023D8C9 500' | Out-Null }
    Start-Sleep 6
}
$procs = Get-Process Fallout4 | Sort-Object StartTime
$cores = [Environment]::ProcessorCount
$fps = @{ 1 = @(); 2 = @() }
$cpu0 = $procs | ForEach-Object { $_.Refresh(); $_.TotalProcessorTime.TotalSeconds }
$f0 = 1, 2 | ForEach-Object { [int](Dev $_ 'alive') }
$t0 = Get-Date
$gpu = @(); $vram = @()
$last = $f0; $lastT = $t0
while (((Get-Date) - $t0).TotalSeconds -lt $Seconds) {
    foreach ($p in 1, 2) { Dev $p "pad $((Get-Random -Minimum -30000 -Maximum 30000)) 30000 8000 0 0 $(if ($Combat) { 1 } else { 0 }) 0 1800" | Out-Null }
    Start-Sleep -Milliseconds 1700
    $now = Get-Date
    $f = 1, 2 | ForEach-Object { [int](Dev $_ 'alive') }
    $dt = ($now - $lastT).TotalSeconds
    foreach ($p in 1, 2) { $fps[$p] += [Math]::Round(($f[$p - 1] - $last[$p - 1]) / $dt, 1) }
    $last = $f; $lastT = $now
    try {
        $g = (Get-Counter '\GPU Engine(*engtype_3D)\Utilization Percentage' -ErrorAction Stop).CounterSamples | Where-Object { $_.InstanceName -match ($procs.Id -join '|pid_').Insert(0, 'pid_') }
        $gpu += [Math]::Round(($g | Measure-Object CookedValue -Sum).Sum, 1)
        $v = (Get-Counter '\GPU Process Memory(*)\Dedicated Usage' -ErrorAction Stop).CounterSamples | Where-Object { $_.InstanceName -match ($procs.Id -join '|pid_').Insert(0, 'pid_') }
        $vram += [int](($v | Measure-Object CookedValue -Sum).Sum / 1MB)
    } catch { }
}
$elapsed = ((Get-Date) - $t0).TotalSeconds
$f1 = 1, 2 | ForEach-Object { [int](Dev $_ 'alive') }
$i = 0
foreach ($proc in $procs) {
    $proc.Refresh()
    $p = $i + 1
    $avg = [Math]::Round(($f1[$i] - $f0[$i]) / $elapsed, 1)
    $s = $fps[$p] | Sort-Object
    $low = if ($s.Count) { $s[[int]($s.Count * 0.05)] } else { 0 }
    $cpu = [Math]::Round(($proc.TotalProcessorTime.TotalSeconds - $cpu0[$i]) / $elapsed / $cores * 100, 1)
    $net = Net $p
    Check "performance ($label): Player $p frame rate" ($avg -ge 30) "average $avg fps, lowest 2-second stretch $(($s | Select-Object -First 1)) fps, 5th percentile $low fps; CPU $cpu% of $cores cores; memory $([int]($proc.WorkingSet64 / 1MB)) MB; round trip $(Field $net 'rtt=(\S+)'); held frames $(Field $net 'held=(\S+)')"
    $i++
}
if ($gpu.Count) { Result "performance ($label): graphics card" 'PASS' "both games together: 3D load average $([int](($gpu | Measure-Object -Average).Average))%, peak $([int](($gpu | Measure-Object -Maximum).Maximum))%; video memory $(($vram | Measure-Object -Maximum).Maximum) MB" }
else { Result "performance ($label): graphics card" 'UNVERIFIED' 'the GPU counters were not readable on this PC' }
if ($Combat) {
    foreach ($p in 1, 2) { foreach ($m in [regex]::Matches((Dev $p 'actors 4000'), "(FF[0-9A-F]{6}) '(Feral Ghoul|Raider)' dead=false")) { Dev $p "console $($m.Groups[1].Value).kill" | Out-Null } }
    foreach ($p in 1, 2) { DevAll $p @('console tgm') }
}
if ($Log) { SaveResults $Log }
