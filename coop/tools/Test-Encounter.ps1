# Copyright (c) 2026 Skitzelles - part of COOP Fallout (fork of F4Multiplayer). GPL-3.0-or-later; see LICENSE.
# Enemies one player's game brings to life must come to life in the other's (Red Rocket mole
# rats), also across an interior/exterior boundary. Needs a running test session.
param([string]$Log)
. "$PSScriptRoot\TestLib.ps1"
$rats = '0001D969', '0001D96B', '00022CDA'
function On([int]$Player, [string]$Ref) { (Dev $Player "console $Ref.getdisabled" ) | Out-Null; (Field (Dev $Player "refinfo $Ref") '3d=(\S+)') -eq 'true' }
function RatsOn([int]$Player) { ($rats | Where-Object { On $Player $_ }).Count }

Sturdy; foreach ($p in 1, 2) { DevAll $p @('console tgm', 'console coc RedRocketExt') }
Start-Sleep 30
$rat = RefPos 1 $rats[0]
foreach ($activator in 1, 2) {
    $watcher = 3 - $activator
    # Start from both games having them switched off.
    foreach ($p in 1, 2) { foreach ($r in $rats) { Dev $p "console $r.disable" | Out-Null } }
    Start-Sleep 4
    MoveTo $activator $rat 200 0 120
    MoveTo $watcher $rat 2500 1500 300        # well away from the cave under the station
    Start-Sleep 5
    $before = "P$activator $(RatsOn $activator)/3, P$watcher $(RatsOn $watcher)/3"
    foreach ($r in $rats) { Dev $activator "console $r.enable" | Out-Null }   # what the game's trigger does
    $ok = WaitUntil { (RatsOn $watcher) -eq 3 } 25
    $gaps = $rats | ForEach-Object { Gap (RefPos $activator $_) (RefPos $watcher $_) }
    $on = Field (Net $watcher) 'switchedOn=(\d+)'
    Check "encounter: P$activator brings the mole rats to life, P$watcher gets them" $ok "switched on before: $before; after: P$activator $(RatsOn $activator)/3, P$watcher $(RatsOn $watcher)/3 (switchedOn=$on); position gaps $($gaps -join ', ')"
    $dupes = ([regex]::Matches((Dev $watcher 'actors 6000'), "'Mole Rat' dead=false")).Count
    Check "encounter: no duplicate mole rats in P$watcher" ($dupes -le 3) "$dupes live mole rats near P$watcher"
}
Shot 'encounter_molerats'

# Interior / exterior: an enemy appears inside while the other player is outside; they walk in.
DevAll 1 @('console coc ConcordMuseum01'); DevAll 2 @('console coc ConcordExt')
Start-Sleep 30
$made = Dev 1 'spawn 001D475F 300'
$orig = Field $made 'ref=([0-9A-F]{8})'
DevAll 1 @("console $orig.modav health 50000", "console $orig.resethealth")
Start-Sleep 6
$net = NetOf 1 $orig
$outside = LocalOf 2 $net
Check 'encounter: nothing appears outside for an enemy that is inside' (-not $outside) "enemy $orig ($net) is inside the museum with P1; P2 outside has copy '$outside'"
DevAll 2 @('console coc ConcordMuseum01')
$copy = ''
$ok = WaitUntil { ($script:copy = LocalOf 2 $net) } 45
Start-Sleep 3
$gap = if ($ok) { Gap (RefPos 1 $orig) (RefPos 2 $copy) } else { -1 }
Check 'encounter: the enemy is there when the other player walks in' ($ok -and $gap -lt 200) "P2's copy '$copy', $gap units from the original"
Dev 1 "console $orig.kill" | Out-Null
$ok = WaitUntil { $copy -and (IsDead 2 $copy) } 10
Check 'encounter: it dies in both games' $ok "original killed in P1; copy dead in P2: $ok"
foreach ($p in 1, 2) { DevAll $p @('console tgm') }
if ($Log) { SaveResults $Log }
