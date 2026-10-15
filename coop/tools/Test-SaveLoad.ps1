# Copyright (c) 2026 Skitzelles - part of COOP Fallout (fork of F4Multiplayer). GPL-3.0-or-later; see LICENSE.
# Saving and loading: shared loot and kills must still be right after each player saves and
# loads, and nothing may be duplicated. Needs a running test session, both players together.
param([string]$Log)
. "$PSScriptRoot\TestLib.ps1"
$box = '000A8826'      # a mailbox in Sanctuary
$saves = Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'My Games\Fallout4\Saves'
foreach ($p in 1, 2) { DevAll $p @('console coc SanctuaryExt') }
Start-Sleep 30
Sturdy; foreach ($p in 1, 2) { DevAll $p @('console tgm') }
MoveTo 2 (PlayerPos 1) 300 200 50
Start-Sleep 5

# Shared loot, then both save.
foreach ($p in 1, 2) { $have = Count $p $box f; if ($have) { Dev $p "console $box.removeitem f $have" | Out-Null }; Dev $p "console $box.additem f 50" | Out-Null }
Start-Sleep 2
Dev 1 "move $box 14 f 14" | Out-Null      # Player 1 takes 20
Start-Sleep 3
Dev 2 "move $box 14 f A" | Out-Null       # Player 2 takes 10
Start-Sleep 3
Check 'save: loot agrees before saving' ((Count 1 $box f) -eq 20 -and (Count 2 $box f) -eq 20) "caps in the box: P1 $(Count 1 $box f), P2 $(Count 2 $box f) (50 - 20 - 10)"
$name = 'cooptest_' + (Get-Random -Maximum 99999)
$caps1 = Count 1 14 f; $caps2 = Count 2 14 f
foreach ($p in 1, 2) { DevAll $p @("console save $name") }
Start-Sleep 10
$files = foreach ($p in 1, 2) { Test-Path (Join-Path $saves "Coop_Test_P$p\$name.fos") }
$originals = (Get-ChildItem $saves -File).Count
Check 'save: each player saves into their own folder' ($files[0] -and $files[1]) "Coop_Test_P1\$name.fos: $($files[0]); Coop_Test_P2\$name.fos: $($files[1]); files in the single-player Saves folder: $originals"

# More happens after the save: Player 2 takes 5 more and a ghoul dies.
Dev 2 "move $box 14 f 5" | Out-Null
$made = Dev 1 'spawn 001D475F 400'
$orig = Field $made 'ref=([0-9A-F]{8})'
Start-Sleep 6
Dev 1 "console $orig.kill" | Out-Null
Start-Sleep 4
Check 'save: later loot agrees' ((Count 1 $box f) -eq 15 -and (Count 2 $box f) -eq 15) "caps in the box: P1 $(Count 1 $box f), P2 $(Count 2 $box f)"

# Player 1 loads the earlier save: the session's later changes are applied again, their own are not doubled.
DevAll 1 @("console load $name")
Start-Sleep 30
$ok = WaitUntil { (Field (Net 1) 'status=(\S+)') -eq 'joined' -and (Count 1 $box f) -eq 15 } 30
Check 'load: Player 1 reloads, the box catches up with the session' $ok "caps in the box: P1 $(Count 1 $box f), P2 $(Count 2 $box f) (expected 15); P1 carries $(Count 1 14 f) (carried $caps1 when saving)"
Check 'load: Player 1''s own caps are not doubled or lost' ((Count 1 14 f) -eq $caps1) "P1 carries $(Count 1 14 f), carried $caps1 when saving"

# Player 2 loads too: their later take of 5 is undone in their inventory, so those 5 are back in the box for everyone?
# (The session keeps what happened: the 5 stay taken. Player 2's inventory is the saved one.)
DevAll 2 @("console load $name")
Start-Sleep 30
$ok = WaitUntil { (Field (Net 2) 'status=(\S+)') -eq 'joined' } 30
Start-Sleep 5
Check 'load: both back in the session after loading' ($ok -and (Field (Net 1) 'status=(\S+)') -eq 'joined') "P1 $(Field (Net 1) 'status=(\S+)'), P2 $(Field (Net 2) 'status=(\S+)')"
$b1 = Count 1 $box f; $b2 = Count 2 $box f
Check 'load: both games agree on the box after both loaded' ($b1 -eq $b2) "caps in the box: P1 $b1, P2 $b2; P2 carries $(Count 2 14 f) (carried $caps2 when saving)"
$total = $b2 + ((Count 1 14 f) - $caps1 + 20) + ((Count 2 14 f) - $caps2 + 10)
Check 'load: no caps created by loading' ($total -le 50) "box $b2 + taken by P1 $((Count 1 14 f) - $caps1 + 20) + taken by P2 $((Count 2 14 f) - $caps2 + 10) = $total of the original 50"
$stand1 = ([regex]::Matches((Dev 1 'actors 8000'), "'Settler' dead=false")).Count
$stand2 = ([regex]::Matches((Dev 2 'actors 8000'), "'Settler' dead=false")).Count
Check 'load: one stand-in per player, none left behind' ($stand1 -le 1 -and $stand2 -le 1) "settler-type actors near P1: $stand1, near P2: $stand2"
foreach ($p in 1, 2) { DevAll $p @('console tgm') }
if ($Log) { SaveResults $Log }
