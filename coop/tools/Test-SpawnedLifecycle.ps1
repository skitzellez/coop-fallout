# Copyright (c) 2026 Skitzelles - part of COOP Fallout (fork of F4Multiplayer). GPL-3.0-or-later; see LICENSE.
# Runtime-created enemies across saving, loading and walking away: there must always be exactly
# one of the enemy in each game that is near it, and none left behind.
# Needs a running test session with both players together in an exterior.
param([string]$Log)
. "$PSScriptRoot\TestLib.ps1"
function Ghouls([int]$Player) { ([regex]::Matches((Dev $Player 'actors 6000'), "'Feral Ghoul' dead=false")).Count }
function Spawned([int]$Player) { Field (Net $Player) '(spawned: mine=\d+ theirs=\d+ copies=\d+)' }

Sturdy; foreach ($p in 1, 2) { DevAll $p @('console tgm') }
$home1 = PlayerPos 1
$g1 = Ghouls 1; $g2 = Ghouls 2
$made = Dev 1 'spawn 001D475F 400'
$orig = Field $made 'ref=([0-9A-F]{8})'
DevAll 1 @("console $orig.modav health 50000", "console $orig.resethealth")  # so nothing kills it during the test
$save = 'cooptest_' + (Get-Random -Maximum 99999)
$ok = WaitUntil { (Ghouls 2) -eq $g2 + 1 } 12
Check 'lifecycle: copy appears' $ok "live feral ghouls P1 $g1 -> $(Ghouls 1), P2 $g2 -> $(Ghouls 2)"

# The player with the copy saves and loads.
DevAll 2 @("console save $save")
Start-Sleep 8
Check 'lifecycle: copy comes back after a save' ((Ghouls 2) -eq $g2 + 1) "P2 live feral ghouls $(Ghouls 2) (expected $($g2 + 1)); $(Spawned 2)"
DevAll 2 @("console load $save")
Start-Sleep 25
$ok = WaitUntil { (Ghouls 2) -eq $g2 + 1 } 20
Check 'lifecycle: one copy after the copy holder reloads' $ok "P2 live feral ghouls $(Ghouls 2) (expected $($g2 + 1)); $(Spawned 2)"

# The player who has the original saves and loads: its ghoul is in that save.
DevAll 1 @("console save $save")
Start-Sleep 8
DevAll 1 @("console load $save")
Start-Sleep 25
$ok = WaitUntil { (Ghouls 1) -eq $g1 + 1 -and (Ghouls 2) -eq $g2 + 1 } 25
Check 'lifecycle: one of it in each game after the owner reloads' $ok "live feral ghouls P1 $(Ghouls 1) (expected $($g1 + 1)), P2 $(Ghouls 2) (expected $($g2 + 1)); P1 $(Spawned 1); P2 $(Spawned 2)"

# The owner walks far away: the other game takes the enemy over and keeps it.
DevAll 1 @('console coc ConcordExt')
Start-Sleep 30
$owned2 = [int](Field (Net 2) 'npcs: owned=(\d+)')
Check 'lifecycle: stays with the player who is still there' ((Ghouls 2) -eq $g2 + 1 -and $owned2 -ge 1) "P2 live feral ghouls $(Ghouls 2), NPCs P2 runs: $owned2; P1 $(Spawned 1)"

# Everyone leaves: it is withdrawn and no copy is left behind.
DevAll 2 @('console coc ConcordExt')
Start-Sleep 35
$w = Field (Net 1) 'withdrawn=(\d+)'
Check 'lifecycle: withdrawn when nobody is near' ((Spawned 2) -match 'copies=0') "P1 withdrawn=$w; P1 $(Spawned 1); P2 $(Spawned 2)"

# Both come back: one again in each game.
foreach ($p in 1, 2) { Dev $p ("setpos 14 {0:F0} {1:F0} {2:F0}" -f $home1[0], $home1[1], ($home1[2] + 50)) | Out-Null }
DevAll 1 @('console coc SanctuaryExt'); DevAll 2 @('console coc SanctuaryExt')
Start-Sleep 30
foreach ($p in 1, 2) { Dev $p ("setpos 14 {0:F0} {1:F0} {2:F0}" -f ($home1[0] + 200 * $p), $home1[1], ($home1[2] + 50)) | Out-Null }
$ok = WaitUntil { (Ghouls 1) -eq (Ghouls 2) -and (Ghouls 1) -le $g1 + 1 } 30
Check 'lifecycle: same count in both games after returning' $ok "live feral ghouls P1 $(Ghouls 1), P2 $(Ghouls 2) (started $g1 / $g2); P1 $(Spawned 1); P2 $(Spawned 2)"
foreach ($p in 1, 2) { DevAll $p @('console tgm') }
if ($Log) { SaveResults $Log }
