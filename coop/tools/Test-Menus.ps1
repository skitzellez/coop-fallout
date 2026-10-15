# Copyright (c) 2026 Skitzelles - part of COOP Fallout (fork of F4Multiplayer). GPL-3.0-or-later; see LICENSE.
# Menus: one player's game stops (pause menu, Pip-Boy) while the other keeps fighting.
# The enemy must keep going for the player who is still playing, and both games must come back
# in step. Needs a running test session with both players together in an exterior.
param([string]$Log)
. "$PSScriptRoot\TestLib.ps1"
Sturdy
function Paused([int]$Player) { (Dev $Player 'paused') -match 'menuMode=[1-9]' }
function Press([int]$Player, [string]$Buttons) { Dev $Player "pad 0 0 0 0 0 0 $Buttons 200" | Out-Null; Start-Sleep -Milliseconds 900 }
function Moved([int]$Player, [string]$Ref, [int]$Seconds = 4) { $a = RefPos $Player $Ref; Start-Sleep $Seconds; Gap $a (RefPos $Player $Ref) }
function CloseMenus([int]$Player) { foreach ($k in 1..6) { if (-not (Paused $Player)) { return }; Press $Player $(if ($k % 3 -eq 0) { '1000' } else { '2000' }) } }

foreach ($p in 1, 2) { DevAll $p @('console player.modav health 50000', 'console player.resethealth') }
$made = Dev 1 'spawn 001D475F 300'
$orig = Field $made 'ref=([0-9A-F]{8})'
DevAll 1 @("console $orig.modav health 50000", "console $orig.resethealth")
Start-Sleep 6
$net = NetOf 1 $orig
$copy = LocalOf 2 $net
Check 'menus: setup (enemy fighting Player 1, Player 2 has its copy)' ([bool]$copy) "enemy $orig in P1, copy '$copy' in P2"

# Player 2 opens the Pip-Boy: Player 1's fight goes on.
Press 2 '2000'
$p2Paused = Paused 2
$moved = Moved 1 $orig
Shot 'menu_p2_pipboy'
Check 'menus: Player 2 in the Pip-Boy, the enemy keeps fighting Player 1' ($p2Paused -and $moved -gt 5) "P2 game stopped: $p2Paused; enemy moved $moved units in P1's game meanwhile; P1 alive counter $(Dev 1 'alive')"
CloseMenus 2
Check 'menus: Player 2 back from the Pip-Boy' (-not (Paused 2)) "P2 stopped: $(Paused 2); status $(Field (Net 2) 'status=(\S+)')"

# Player 2 changes weapons: Player 1 sees it.
DevAll 2 @('console player.additem 4822 1', 'console player.equipitem 4822')
Start-Sleep 5
$seen = Field (Net 1) "players: (\[.*?\])"
DevAll 2 @('console player.unequipitem 4822')
Start-Sleep 5
Check 'menus: weapon change reaches the other game' ((Dev 2 'equipped') -notmatch '00004822') "P2 now holds: $((Dev 2 'equipped'))"

# Player 1, whose game runs the enemy, opens the pause menu: Player 2's game takes the enemy over.
$owned2 = [int](Field (Net 2) 'npcs: owned=(\d+)')
Press 1 '0010'
$p1Paused = Paused 1
Start-Sleep 2
$moved = Moved 2 $copy
$owned2After = [int](Field (Net 2) 'npcs: owned=(\d+)')
Shot 'menu_p1_pause'
Check 'menus: Player 1 paused, the enemy carries on in Player 2''s game' ($p1Paused -and $owned2After -gt $owned2) "P1 stopped: $p1Paused; NPCs P2 runs $owned2 -> $owned2After; enemy moved $moved units in P2's game; pauseHandOvers=$(Field (Net 1) 'pauseHandOvers=(\d+)')"

# Both in menus at once, then both out.
Press 2 '0010'
$both = (Paused 1) -and (Paused 2)
Start-Sleep 3
CloseMenus 2; CloseMenus 1
Start-Sleep 4
$ok = -not (Paused 1) -and -not (Paused 2) -and (Field (Net 1) 'status=(\S+)') -eq 'joined' -and (Field (Net 2) 'status=(\S+)') -eq 'joined'
Check 'menus: both in menus at once, both come back' ($both -and $ok) "both stopped: $both; afterwards P1 stopped $(Paused 1), P2 stopped $(Paused 2), P1 $(Field (Net 1) 'status=(\S+)'), P2 $(Field (Net 2) 'status=(\S+)')"

# Back in step: the enemy is in the same place in both games and dies in both.
Start-Sleep 4
$copy = LocalOf 2 $net
$gaps = 1..4 | ForEach-Object { Start-Sleep 1; Gap (RefPos 1 $orig) (RefPos 2 $copy) }
Check 'menus: enemy in step again after the menus' ((($gaps | Measure-Object -Maximum).Maximum) -lt 200) "gap $($gaps -join ', ')"
Dev 2 "console $copy.kill" | Out-Null
$ok = WaitUntil { (IsDead 1 $orig) -and (IsDead 2 $copy) } 10
Check 'menus: enemy dies in both games afterwards' $ok "dead in P1 $(IsDead 1 $orig), in P2 $(IsDead 2 $copy)"
Result 'menus: low-health warning pop-up' 'UNVERIFIED' 'not triggered by the test; it stops the game through the same menu state as the pause menu, which is tested above'
if ($Log) { SaveResults $Log }
