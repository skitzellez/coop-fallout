# Copyright (c) 2026 Skitzelles - part of COOP Fallout (fork of F4Multiplayer). GPL-3.0-or-later; see LICENSE.
# Host rules and starting kit: run in a TEST session (Start-TestSession.ps1 -FreshCopy [-Background]).
#  - Player 2 follows Player 1's (the host's) difficulty, also after changing its own.
#  - Kill XP is shared in full.
#  - A character without Pip-Boy and with locked fighting/menu controls is repaired by itself.
. "$PSScriptRoot\TestLib.ps1"
function Rule([int]$p, [string]$name) { Field (Dev $p 'rules') "$name=(\S+)" }
function Xp([int]$p) { [double](Field (Dev $p 'party') ' xp=(\S+)') }
Sturdy

# --- difficulty
Check 'rules: Player 1 is the host, Player 2 follows' ((Dev 1 'rules') -match '^rules: host' -and (WaitUntil { (Dev 2 'rules') -match '^rules: following' } 20)) "$(Dev 2 'rules')"
foreach ($level in 3, 1, 2) {
    Dev 1 "rules $level" | Out-Null
    $ok = WaitUntil { (Rule 2 'difficulty') -eq "$level" } 15
    Check "rules: host sets difficulty $level, Player 2 gets it" $ok "P1=$(Rule 1 'difficulty') P2=$(Rule 2 'difficulty')"
}
Dev 2 'rules 0' | Out-Null     # the joining player changes it in their own game
$back = WaitUntil { (Rule 2 'difficulty') -eq '2' } 15
Check 'rules: Player 2 changing its own difficulty is put back to the host''s' $back "P2=$(Rule 2 'difficulty') (host 2)"

# --- XP share: Player 1 kills something next to Player 2. (A console kill pays no XP by itself, so the
#     XP is credited by console right after it; what is tested is that kill XP goes across in full.)
Check 'rules: XP share is 100% in both games' ((Rule 1 'xpShare') -eq '1.00' -and (Rule 2 'xpShare') -eq '1.00') "P1=$(Rule 1 'xpShare') P2=$(Rule 2 'xpShare')"
MoveTo 2 (PlayerPos 1) 150 0
Start-Sleep 4
$ref = Field (Dev 1 'spawn 001D475F 400') 'ref=([0-9A-F]{8})'
Start-Sleep 4
$x1 = Xp 1; $x2 = Xp 2
DevAll 1 @("console $ref.kill 14", 'console player.modav experience 40')
$shared = WaitUntil { (Xp 2) -gt $x2 } 20
Start-Sleep 2
$g1 = (Xp 1) - $x1; $g2 = (Xp 2) - $x2
Check 'rules: kill XP reaches the other player in full' ($shared -and $g1 -gt 0 -and [Math]::Abs($g1 - $g2) -le 1) "Player 1 +$g1, Player 2 +$g2  ($(Field (Dev 1 'party') '(xpWithheld=\S+)'))"

# --- starting kit, part 1: fighting and menus locked the way a skipped opening leaves them
function Short([string]$t) { $t.Substring(0, [Math]::Min(100, $t.Length)) }
function PressB { Dev 2 'pad 0 0 0 0 0 0 2000 200' | Out-Null; Start-Sleep 2 }
Dev 2 'draw off' | Out-Null; Start-Sleep 2
Dev 2 'kit lock' | Out-Null
$before = Short (Dev 2 'kit')
PressB
$noMenu = -not (MenuOpen 2)
if (-not $noMenu) { PressB }
Dev 2 'pad 0 0 0 0 0 255 0 300' | Out-Null; Start-Sleep 2
$noDraw = (Dev 2 'equipped') -match 'drawn=false'
Check 'kit: with the controls locked the Pip-Boy does not open and the weapon stays away' ($noMenu -and $noDraw) "Pip-Boy stayed shut: $noMenu, weapon stayed away: $noDraw; $before"
$released = WaitUntil { (Dev 2 'kit') -match 'lockedUser=000' } 45
Check 'kit: locked controls are released by themselves' $released (Short (Dev 2 'kit'))
PressB
$opens = (Dev 2 'paused') -match 'pipboy=true'
Check 'kit: the Pip-Boy opens again with the controller' $opens (Dev 2 'paused')
if (MenuOpen 2) { PressB }
Dev 2 'pad 0 0 0 0 0 255 0 300' | Out-Null; Start-Sleep 3
Check 'kit: the weapon can be drawn with the trigger again' ((Dev 2 'equipped') -match 'drawn=true') (Dev 2 'equipped')

# --- starting kit, part 2: no Pip-Boy at all
Dev 2 'console player.removeitem 21B3B 1' | Out-Null
Start-Sleep 1
$gone = (Dev 2 'kit') -match 'pipboy=0'
$backAgain = WaitUntil { (Dev 2 'kit') -match 'pipboy=1' } 20
Check 'kit: a missing Pip-Boy is given back and worn' ($gone -and $backAgain -and (Dev 2 'equipped') -match 'Pip-Boy') "removed: $gone; $(Dev 2 'equipped')"
PressB
Check 'kit: and it opens' ((Dev 2 'paused') -match 'pipboy=true') (Dev 2 'paused')
if (MenuOpen 2) { PressB }