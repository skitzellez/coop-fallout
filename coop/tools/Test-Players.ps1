# Copyright (c) 2026 Skitzelles - part of COOP Fallout (fork of F4Multiplayer). GPL-3.0-or-later; see LICENSE.
# Player health, damage through a stand-in, going down and being helped up.
# Needs a running test session with both players together in an exterior.
param([string]$Log)
. "$PSScriptRoot\TestLib.ps1"
function MyHp([int]$Player) { [double](Field (Dev $Player 'pos') 'hp=(\S+)') }
function Down([int]$Player) { (Field (Net $Player) 'downed: essential=\S+ down=(\S+)') -eq 'true' }

foreach ($p in 1, 2) { DevAll $p @('console player.resethealth') }
Start-Sleep 2
# Each player's health is their own.
$a0 = MyHp 1; $b0 = MyHp 2
DevAll 1 @('console player.damageav health 25')
Start-Sleep 4
$a1 = MyHp 1; $b1 = MyHp 2
$seen = Field (Net 2) '\[1 hp=(\d+)'
Check 'players: health is each player''s own' ($a1 -lt $a0 -and $b1 -eq $b0) "P1 $a0 -> $a1, P2 $b0 -> $b1; P2's game shows P1 at $seen%"
DevAll 1 @('console player.restoreav health 500')
Start-Sleep 3
Check 'players: healing shows in the other game' ((Field (Net 2) '\[1 hp=(\d+)') -eq '100') "P1 healed to $(MyHp 1); P2's game shows P1 at $(Field (Net 2) '\[1 hp=(\d+)')%"

# An enemy in Player 1's game hits Player 2's stand-in: Player 2 is hurt.
# (At Red Rocket: nobody friendly around for the enemy to go for instead.)
foreach ($p in 1, 2) { DevAll $p @('console coc RedRocketExt') }
Start-Sleep 30
DevAll 2 @('console player.modav health 3000', 'console player.resethealth')
MoveTo 2 (PlayerPos 1) 200 0 20
Start-Sleep 4
$stand = Field (Net 1) 'puppet=(\S+)'
$made = Dev 1 'spawn 001D475F 300'
$orig = Field $made 'ref=([0-9A-F]{8})'
DevAll 1 @("console $orig.modav health 50000", "console $orig.resethealth", "console $orig.moveto $stand")
MoveTo 1 (PlayerPos 2) 4500 0 150      # Player 1 well away: the stand-in is the nearest target
Start-Sleep 2
$taken0 = [int](Field (Net 2) 'hits: taken=(\d+)'); $hp0 = MyHp 2
$ok = WaitUntil { [int](Field (Net 2) 'hits: taken=(\d+)') -gt $taken0 } 30
$hp1 = MyHp 2; $taken1 = [int](Field (Net 2) 'hits: taken=(\d+)')
$target = Field (Dev 1 "combat $orig") 'target=(\S+)'
Shot 'players_standin_hit'
if ($ok) { Check 'players: hits on a stand-in hurt the real player' ($hp1 -lt $hp0) "ghoul in P1's game attacking P2's stand-in ($stand): P2 took $($taken1 - $taken0) hits, health $hp0 -> $hp1" }
else { Result 'players: hits on a stand-in hurt the real player' 'UNVERIFIED' "no hit came through in 30 s (the ghoul's target in P1's game: $target; stand-in $stand; P2 health $hp0 -> $hp1)" }
Dev 1 "console $orig.kill" | Out-Null
MoveTo 1 (PlayerPos 2) 300 0 50
Start-Sleep 3
# Going down and being helped up.
foreach ($p in 1, 2) { DevAll $p @('console player.resethealth') }
MoveTo 2 (PlayerPos 1) 900 0 20
Start-Sleep 2
DevAll 1 @('console player.damageav health 999999')
$down = WaitUntil { Down 1 } 8
$friends = Field (Net 2) 'friendsDown=(\d+)'
Shot 'players_down'
Check 'players: a lethal hit knocks the player down instead of killing' $down "P1 down: $down; P2's game counts $friends friend(s) down; P1 $(Field (Dev 1 'pos') '(hp=\S+ dead=\S+)')"
if ($down) {
    $up = $false; $k = 0
    foreach ($off in @(70, 0), @(0, 70), @(-70, 0), @(0, -70), @(70, 70), @(-70, -70)) {      # stand next to them (walls can push us away)
        MoveTo 2 (PlayerPos 1) $off[0] $off[1] 10
        if (WaitUntil { -not (Down 1) } 5) { $up = $true; break }
    }
    Start-Sleep 2
    Check 'players: a friend standing by helps them up' ($up -and (MyHp 1) -gt 0) "P1 down afterwards: $(Down 1), health $(MyHp 1), $(Field (Net 1) '(downs=\d+ revives=\d+ bleedOuts=\d+)'); P2 $(Field (Net 2) '(helped=\d+)')"
    $alive1 = (Dev 1 'pos') -notmatch 'dead=true'
    $shown = Field (Net 2) '\[1 hp=(\d+)'
    Check 'players: alive in both games afterwards' ($alive1 -and [int]$shown -gt 0) "P1 alive in own game: $alive1; P2's game shows P1 at $shown%"
}
foreach ($p in 1, 2) { DevAll $p @('console player.resethealth') }
if ($Log) { SaveResults $Log }
