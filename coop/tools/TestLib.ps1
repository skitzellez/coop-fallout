# Copyright (c) 2026 Skitzelles - part of COOP Fallout (fork of F4Multiplayer). GPL-3.0-or-later; see LICENSE.
# Helpers shared by the automated tests. Dot-source it:  . "$PSScriptRoot\TestLib.ps1"
$script:Tools = $PSScriptRoot
$script:Results = [System.Collections.Generic.List[object]]::new()

function Dev([int]$Player, [string]$Command) {
    $o = & "$script:Tools\devctl.ps1" $Player $Command 2>&1 | Select-Object -Last 1
    if ($o) { $o.ToString() } else { '' }
}
function DevAll([int]$Player, [string[]]$Commands) { & "$script:Tools\devctl.ps1" $Player @Commands | Out-Null }
function Field([string]$Text, [string]$Pattern) { $m = [regex]::Match($Text, $Pattern); if ($m.Success) { $m.Groups[1].Value } else { '' } }
function Pos([string]$Text) {
    $m = [regex]::Match($Text, 'x=(\S+) y=(\S+) z=(\S+)')
    if (-not $m.Success) { return $null }
    [double]$m.Groups[1].Value, [double]$m.Groups[2].Value, [double]$m.Groups[3].Value
}
function PlayerPos([int]$Player) { Pos (Dev $Player 'pos') }
function RefPos([int]$Player, [string]$Ref) { Pos (Dev $Player "refinfo $Ref") }
function Gap($a, $b) { if (-not $a -or -not $b) { return 99999 }; [int][Math]::Sqrt([Math]::Pow($a[0] - $b[0], 2) + [Math]::Pow($a[1] - $b[1], 2)) }
function Hp([int]$Player, [string]$Ref) { [double](Field (Dev $Player "refinfo $Ref") 'hp=(\S+)') }
function IsDead([int]$Player, [string]$Ref) { (Field (Dev $Player "refinfo $Ref") 'dead=(\S+)') -eq 'true' }
function Net([int]$Player) { Dev $Player 'net status' }
function Count([int]$Player, [string]$Ref, [string]$Item) { [int](Dev $Player "count $Ref $Item") }
function MoveTo([int]$Player, $xyz, [double]$dx = 0, [double]$dy = 0, [double]$dz = 40) {
    Dev $Player ("setpos 14 {0:F0} {1:F0} {2:F0}" -f ($xyz[0] + $dx), ($xyz[1] + $dy), ($xyz[2] + $dz)) | Out-Null
}
# Turns a player to face a point (and levels the view).
function Face([int]$Player, $target, [double]$Height = 100) {
    # $Height: how far above the target's feet to aim (the player's eyes are about 120 up).
    $p = PlayerPos $Player
    $a = [Math]::Atan2($target[0] - $p[0], $target[1] - $p[1]) * 180 / [Math]::PI
    if ($a -lt 0) { $a += 360 }
    $flat = [Math]::Sqrt([Math]::Pow($target[0] - $p[0], 2) + [Math]::Pow($target[1] - $p[1], 2))
    $pitch = [Math]::Atan2(($p[2] + 120) - ($target[2] + $Height), [Math]::Max($flat, 1)) * 180 / [Math]::PI
    DevAll $Player @(("console player.setangle z {0:F1}" -f $a), ("console player.setangle x {0:F1}" -f $pitch))
}
# The local form ID a network ID maps to in a player's game ('' if none).
function LocalOf([int]$Player, [string]$NetId) { $v = Field (Net $Player) "<$NetId=([0-9A-F]{8})>"; if ($v -eq '00000000') { '' } else { $v } }
# The network ID a player's game announced for one of its own runtime actors.
function NetOf([int]$Player, [string]$FormId) { Field (Net $Player) "<(FD[0-9A-F]{6})=$FormId>" }
function Triggers([int]$Player) {
    $tok = (Dev $Player 'triggers') -split ' ' | Where-Object { $_ }
    ($tok | Group-Object | Sort-Object Count -Descending | Select-Object -First 16 | ForEach-Object { "$($_.Name)x$($_.Count)" }) -join ' '
}
function Shot([string]$Name) { & "$script:Tools\Shot.ps1" $Name | Out-Null }
function WaitUntil([scriptblock]$Condition, [int]$Seconds = 15) {
    $end = (Get-Date).AddSeconds($Seconds)
    while ((Get-Date) -lt $end) { if (& $Condition) { return $true }; Start-Sleep -Milliseconds 500 }
    $false
}
# Records one result line. Status: PASS, FAIL or UNVERIFIED.
function Result([string]$Test, [string]$Status, [string]$Detail) {
    $script:Results.Add([pscustomobject]@{ Test = $Test; Status = $Status; Detail = $Detail })
    '{0,-10} {1} - {2}' -f $Status, $Test, $Detail
}
function Check([string]$Test, [bool]$Ok, [string]$Detail) { Result $Test $(if ($Ok) { 'PASS' } else { 'FAIL' }) $Detail }
function SaveResults([string]$Path) { $script:Results | ForEach-Object { "$($_.Status)`t$($_.Test)`t$($_.Detail)" } | Add-Content $Path }

# Test players must not be hurt by accident: what hits a player's stand-in in the other game is passed on
# to the real player (god mode does not stop that), and at low health the game opens its "Your health is
# low" box, which stops that game and holds back every console command of the test.
function Sturdy { foreach ($p in 1, 2) { DevAll $p @('console player.modav health 50000', 'console player.resethealth') } }
# Is a box or menu open in that player's game?
function MenuOpen([int]$Player) { (Dev $Player 'paused') -match 'menuMode=[1-9]' }
# Both players in the same place (same interior, or the same outdoor world)?
function SamePlace { $a = Dev 1 'status'; $b = Dev 2 'status'; if ((Field $a 'interior=(\S+)') -eq 'true' -or (Field $b 'interior=(\S+)') -eq 'true') { (Field $a 'cell=(\S+)') -eq (Field $b 'cell=(\S+)') } else { (Field $a 'worldspace=(\S+)') -eq (Field $b 'worldspace=(\S+)') } }
