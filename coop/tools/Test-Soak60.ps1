# Copyright (c) 2026 Skitzelles - part of COOP Fallout (fork of F4Multiplayer). GPL-3.0-or-later; see LICENSE.
# Real-time stability run: both games for -Minutes (default 60) at normal game speed with changing
# activity - moving, fighting, looting, menus, travel between cells, in and out of a building,
# saving, loading, going down and being helped up, changing equipment. One line per minute goes
# to evidence\soak60.log; the last lines say whether the two players still see and affect each other.
# Starts its own test session on fresh copies of the co-op saves.
param([int]$Minutes = 60)
$t = $PSScriptRoot
$root = Split-Path $t -Parent
$log = Join-Path $root 'evidence\soak60.log'
. "$t\TestLib.ps1"
function Note([string]$Line) { "$(Get-Date -Format HH:mm:ss) $Line" | Add-Content $log }
function Status([int]$p) { Field (Net $p) 'status=(\S+)' }
# Only when both are in the same place: the same coordinates in another world are under the ground.
function Together { if (SamePlace) { MoveTo 2 (PlayerPos 1) 300 200 50; Start-Sleep 4 } else { Note "  not together: P1 $(Field (Dev 1 'status') "(cell=\S+ interior=\S+)"), P2 $(Field (Dev 2 'status') "(cell=\S+ interior=\S+)")" } }
# A box the game opened by itself (not one the test opened) is written down, then closed with that player's A button.
function Boxes([string]$When) { foreach ($p in 1, 2) { if (MenuOpen $p) { Note "  P$p has a box or menu open $When ($(Dev $p 'paused')); pressing A on that player's pad (injected)"; Dev $p 'pad 0 0 0 0 0 0 1000 200' | Out-Null; Start-Sleep 2; $script:boxes++ } } }
function Down([int]$p) { (Field (Net $p) 'downed: essential=\S+ down=(\S+)') -eq 'true' }
function Walk([int]$Seconds) {
    $end = (Get-Date).AddSeconds($Seconds); $k = 0
    while ((Get-Date) -lt $end) {
        $dirs = @(@(0, 30000), @(30000, 0), @(0, -30000), @(-30000, 0))
        foreach ($p in 1, 2) { $d = $dirs[($k + $p) % 4]; Dev $p "pad $($d[0]) $($d[1]) 9000 0 0 0 $(if ($k % 5 -eq 4) { '8000' } else { '0' }) 2800" | Out-Null }
        Start-Sleep 3; $k++
    }
}

"soak start $(Get-Date -Format s), $Minutes minutes, real time (timescale untouched)" | Set-Content $log
& "$t\Start-TestSession.ps1" -FreshCopy | Out-Null
$boxes = 0; Sturdy
foreach ($p in 1, 2) { DevAll $p @('console player.additem 4822 1', 'console player.additem 1f276 2000', 'console player.additem 23736 20') }
Together
$places = 'ConcordExt', 'ConcordMuseum01', 'ConcordExt', 'RedRocketExt', 'SanctuaryExt'
$place = 0; $saved = $null; $events = @{ fights = 0; loots = 0; menus = 0; travels = 0; saves = 0; loads = 0; revives = 0; equips = 0 }
$start = Get-Date; $lastFrames = @(0, 0); $lastT = Get-Date; $mem0 = $null
for ($m = 1; $m -le $Minutes; $m++) {
    $minuteEnd = $start.AddMinutes($m)
    $what = 'walk'
    try {
        switch ($m % 10) {
            1 { $what = 'fight'; Dev 1 'spawn 001D475F 500' | Out-Null; Dev 2 'spawn 0023D8C9 600' | Out-Null; Start-Sleep 4
                foreach ($k in 1..8) { foreach ($p in 1, 2) { DevAll $p @('draw on'); Dev $p "pad 0 0 $((Get-Random -Minimum -9000 -Maximum 9000)) 0 0 1 0 400" | Out-Null }; Start-Sleep 2 }
                foreach ($p in 1, 2) { foreach ($x in [regex]::Matches((Dev $p 'actors 5000'), "(FF[0-9A-F]{6}) '(Feral Ghoul|Raider)' dead=false")) { Dev $p "console $($x.Groups[1].Value).kill" | Out-Null } }
                $events.fights++ }
            2 { $what = 'loot'; $corpse = Field (Dev 1 'actors 5000') "(FF[0-9A-F]{6}) '(?:Feral Ghoul|Raider)' dead=true"
                if ($corpse) { Dev 1 "console $corpse.additem f 40" | Out-Null; $n = NetOf 1 $corpse; $c2 = if ($n) { LocalOf 2 $n } else { '' }
                    if ($c2) { Dev 2 "console $c2.additem f 40" | Out-Null; Start-Sleep 1; Dev 1 "move $corpse 14 f A" | Out-Null; Start-Sleep 2; Dev 2 "move $c2 14 f 5" | Out-Null; Start-Sleep 3
                        Note "  loot: corpse caps P1 $(Count 1 $corpse f) / P2 $(Count 2 $c2 f) (40 - 10 - 5 = 25 expected)" } }
                $events.loots++ }
            3 { $what = 'menus'; Dev 2 'pad 0 0 0 0 0 0 2000 200' | Out-Null; Start-Sleep 6; Dev 2 'pad 0 0 0 0 0 0 2000 200' | Out-Null; Start-Sleep 2
                Dev 1 'pad 0 0 0 0 0 0 0010 200' | Out-Null; Start-Sleep 6; Dev 1 'pad 0 0 0 0 0 0 2000 200' | Out-Null; Start-Sleep 2
                foreach ($p in 1, 2) { foreach ($k in 1..3) { if ((Dev $p 'paused') -match 'menuMode=[1-9]') { Dev $p 'pad 0 0 0 0 0 0 2000 200' | Out-Null; Start-Sleep 1 } } }
                $events.menus++ }
            4 { $what = "travel to $($places[$place % $places.Count])"; foreach ($p in 1, 2) { DevAll $p @("console coc $($places[$place % $places.Count])") }; $place++; Start-Sleep 30; if (-not (SamePlace)) { Boxes 'after travelling'; Start-Sleep 30 }; Together; $events.travels++ }
            5 { $what = 'save'; $saved = "cooptest_soak$m"; foreach ($p in 1, 2) { DevAll $p @("console save $saved") }; Start-Sleep 8; $events.saves++ }
            6 { $what = 'equipment'; foreach ($p in 1, 2) { DevAll $p @('console player.equipitem 4822'); Start-Sleep 2; DevAll $p @('draw on'); Start-Sleep 2; DevAll $p @('draw off') }; $events.equips++ }
            7 { if ($m % 20 -eq 7) { $what = 'down and revive'; $r0 = [int](Field (Net 1) ' revives=(\d+)'); Together; DevAll 1 @('console player.damageav health 999999'); Start-Sleep 4; $wasDown = Down 1
                    $ok = $false; foreach ($off in @(70, 0), @(0, 70), @(-70, 0), @(0, -70), @(70, 70)) { MoveTo 2 (PlayerPos 1) $off[0] $off[1] 10; if (WaitUntil { -not (Down 1) } 5) { break } }; $ok = $wasDown -and [int](Field (Net 1) ' revives=(\d+)') -gt $r0
                    Note "  revive: went down = $wasDown, helped up = $ok; $(Field (Net 1) '(downs=\d+ revives=\d+ bleedOuts=\d+)')"; DevAll 1 @('console player.resethealth'); if ($ok) { $events.revives++ } } }
            8 { if ($m % 20 -eq 18 -and $saved) { $what = "load $saved"; foreach ($p in 1, 2) { DevAll $p @("console load $saved") }; Start-Sleep 40; Together; $events.loads++ } }
        }
    } catch { Note "  activity '$what' stopped: $($_.Exception.Message)" }
    $left = ($minuteEnd - (Get-Date)).TotalSeconds
    if ($left -gt 3) { try { Walk ([int]$left - 1) } catch { Note "  walk stopped: $($_.Exception.Message)" } }
    if ($what -ne 'menus') { Boxes "during '$what'" }
    $procs = @(Get-Process Fallout4 -ErrorAction SilentlyContinue | Sort-Object StartTime)
    if ($procs.Count -lt 2) { Note "min=$m A GAME CLOSED ($($procs.Count) running) during '$what'"; break }
    $now = Get-Date; $line = "min=$m did='$what'"
    foreach ($p in 1, 2) {
        $frames = 0; try { $frames = [int](Dev $p 'alive') } catch { }
        $fps = if ($lastFrames[$p - 1] -and $frames -gt $lastFrames[$p - 1]) { [Math]::Round(($frames - $lastFrames[$p - 1]) / ($now - $lastT).TotalSeconds, 0) } else { '?' }
        $lastFrames[$p - 1] = $frames
        $net = Net $p
        $line += " | P$p fps=$fps mem=$([int]($procs[$p - 1].WorkingSet64 / 1MB))MB $(Field $net 'status=(\S+)') rtt=$(Field $net 'rtt=(\S+)') $(Field $net '(owned=\d+ fast=\d+ mirrored=\d+)') $(Field $net '(copies=\d+)') sees=$(([regex]::Matches((Field $net 'players: (.*?) hits:'), 'puppet=FF')).Count)"
    }
    $lastT = $now
    if (-not $mem0) { $mem0 = $procs | ForEach-Object { [int]($_.WorkingSet64 / 1MB) } }
    Note $line
}
# Still together and able to affect each other?
$procs = @(Get-Process Fallout4 -ErrorAction SilentlyContinue | Sort-Object StartTime)
if ($procs.Count -eq 2) {
    foreach ($p in 1, 2) { DevAll $p @('console coc SanctuaryExt') }; Start-Sleep 30; Together
    $sees = (Field (Net 1) 'players: (.*?) hits:') -match 'puppet=FF' -and (Field (Net 2) 'players: (.*?) hits:') -match 'puppet=FF'
    $box = '000A8826'; foreach ($p in 1, 2) { $h = Count $p $box f; if ($h) { Dev $p "console $box.removeitem f $h" | Out-Null }; Dev $p "console $box.additem f 30" | Out-Null }
    Start-Sleep 2; Dev 2 "move $box 14 f A" | Out-Null; Start-Sleep 4
    $loot = (Count 1 $box f) -eq 20 -and (Count 2 $box f) -eq 20
    $made = Dev 1 'spawn 001D475F 400'; $orig = Field $made 'ref=([0-9A-F]{8})'; Start-Sleep 6; $n = NetOf 1 $orig; $c = if ($n) { LocalOf 2 $n } else { '' }
    if ($c) { Dev 2 "console $c.kill" | Out-Null }; $kill = $c -and (WaitUntil { IsDead 1 $orig } 10)
    $memNow = $procs | ForEach-Object { [int]($_.WorkingSet64 / 1MB) }
    Note "END after $([int]((Get-Date) - $start).TotalMinutes) minutes: both running=True see each other=$sees shared loot works=$loot shared kill works=$kill | memory P1 $($mem0[0]) -> $($memNow[0]) MB, P2 $($mem0[1]) -> $($memNow[1]) MB | fights=$($events.fights) loots=$($events.loots) menus=$($events.menus) travels=$($events.travels) saves=$($events.saves) loads=$($events.loads) revives=$($events.revives) equipment=$($events.equips) boxes the game opened by itself=$boxes"
    Note "RESULT $(if ($sees -and $loot -and $kill) { 'PASS' } else { 'FAIL' })"
} else { Note "RESULT FAIL - a game closed" }
Get-Content $log | Select-Object -Last 4
