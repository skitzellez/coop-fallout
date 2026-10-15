# Copyright (c) 2026 Skitzelles - part of COOP Fallout (fork of F4Multiplayer). GPL-3.0-or-later; see LICENSE.
# Connection recovery: one game crashes or closes, comes back; the host goes away and comes back.
# Needs a running TEST session with both players in the world. Ends with both games running.
param([string]$Log)
. "$PSScriptRoot\TestLib.ps1"
$root = Split-Path $PSScriptRoot -Parent
function GamePid([int]$Player) { $f = Join-Path $root "backups\launcher-pids.txt"; $docs = Join-Path ([Environment]::GetFolderPath('MyDocuments')) "My Games\Fallout4\F4SE\F4Multiplayer_p$Player.pid"; if (Test-Path $docs) { [int](Get-Content $docs | Select-Object -First 1) } else { 0 } }
function Status([int]$Player) { Field (Net $Player) 'status=(\S+)' }
function Sees([int]$Player) { ([regex]::Matches((Field (Net $Player) 'players: (.*?) hits:'), "\[\d+ '")).Count }
function Settlers([int]$Player) { ([regex]::Matches((Dev $Player 'actors 8000'), "'Settler' dead=false")).Count }

Sturdy; foreach ($p in 1, 2) { DevAll $p @('console tgm') }
MoveTo 2 (PlayerPos 1) 300 200 50
Start-Sleep 6
Check 'recovery: setup' ((Status 1) -eq 'joined' -and (Status 2) -eq 'joined' -and (Sees 1) -eq 1) "P1 $(Status 1), P2 $(Status 2); P1 sees $(Sees 1) other player(s)"
# A save for each to come back to.
$name = 'cooptest_' + (Get-Random -Maximum 99999)
foreach ($p in 1, 2) { DevAll $p @("console save $name") }
Start-Sleep 10

# ---- Player 2's game stops responding for a while (suspended), then carries on.
$p2 = Get-Process -Id (GamePid 2) -ErrorAction SilentlyContinue
if ($p2) {
    Add-Type -Namespace Coop -Name Susp -MemberDefinition '[DllImport("ntdll.dll")] public static extern int NtSuspendProcess(System.IntPtr h); [DllImport("ntdll.dll")] public static extern int NtResumeProcess(System.IntPtr h);' -ErrorAction SilentlyContinue
    [void][Coop.Susp]::NtSuspendProcess($p2.Handle)
    Start-Sleep 8
    $during = "P1 $(Status 1), alive $(Dev 1 'alive')"
    [void][Coop.Susp]::NtResumeProcess($p2.Handle)
    $ok = WaitUntil { (Status 2) -eq 'joined' -and (Sees 1) -eq 1 } 40
    Check 'recovery: a game that hangs for 8 s carries on' $ok "while P2 was frozen: $during; afterwards P1 $(Status 1) sees $(Sees 1), P2 $(Status 2) sees $(Sees 2)"
} else { Result 'recovery: a game that hangs for 8 s carries on' 'UNVERIFIED' 'could not find Player 2''s process' }

# ---- Player 2's game crashes (killed).
Stop-Process -Id (GamePid 2) -Confirm:$false -ErrorAction SilentlyContinue
$gone = WaitUntil { (Sees 1) -eq 0 } 40
Start-Sleep 3
Check 'recovery: Player 2 crashes, Player 1 plays on' ($gone -and (Status 1) -eq 'joined' -and (Dev 1 'alive') -match '^\d+$') "P1 $(Status 1), sees $(Sees 1) other players, settler-type actors left near P1: $(Settlers 1)"
Check 'recovery: no stand-in left behind after the crash' ((Settlers 1) -eq 0) "settler-type actors near P1: $(Settlers 1)"

# ---- Player 2 comes back.
& "$PSScriptRoot\Start-OnePlayer.ps1" -Player 2 -Save $name | Out-Null
$ok = WaitUntil { (Status 2) -eq 'joined' -and (Sees 1) -eq 1 -and (Sees 2) -eq 1 } 60
MoveTo 2 (PlayerPos 1) 300 200 50
Start-Sleep 8
Check 'recovery: Player 2 rejoins the same session' $ok "P1 $(Status 1) sees $(Sees 1), P2 $(Status 2) sees $(Sees 2), P2 is player $(Field (Net 2) ' id=(\d+)')"
Check 'recovery: exactly one stand-in each after rejoining' ((Settlers 1) -eq 1 -and (Settlers 2) -eq 1) "settler-type actors near P1: $(Settlers 1), near P2: $(Settlers 2)"

# ---- The host (Player 1) shuts down.
Stop-Process -Id (GamePid 1) -Confirm:$false -ErrorAction SilentlyContinue
$lost = WaitUntil { (Status 2) -ne 'joined' } 40
Start-Sleep 3
Check 'recovery: host gone, Player 2 keeps playing alone' ($lost -and (Dev 2 'alive') -match '^\d+$' -and (Dev 2 'status') -match 'ingame=true') "P2 $(Status 2), in game: $((Dev 2 'status') -match 'ingame=true'), settler-type actors left near P2: $(Settlers 2)"

# ---- The host comes back: Player 2 reconnects by itself.
& "$PSScriptRoot\Start-OnePlayer.ps1" -Player 1 -Save $name | Out-Null
$ok = WaitUntil { (Status 1) -eq 'joined' -and (Status 2) -eq 'joined' -and (Sees 1) -eq 1 -and (Sees 2) -eq 1 } 90
MoveTo 2 (PlayerPos 1) 300 200 50
Start-Sleep 8
Check 'recovery: host restarts, Player 2 reconnects by itself' $ok "P1 $(Status 1) sees $(Sees 1), P2 $(Status 2) sees $(Sees 2)"
Check 'recovery: exactly one stand-in each after the host restart' ((Settlers 1) -eq 1 -and (Settlers 2) -eq 1) "settler-type actors near P1: $(Settlers 1), near P2: $(Settlers 2)"
$saves = Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'My Games\Fallout4\Saves'
$ok = (Test-Path "$saves\Coop_Test_P1\$name.fos") -and (Test-Path "$saves\Coop_Test_P2\$name.fos") -and (Get-Item "$saves\Coop_Test_P1\$name.fos").Length -gt 100000
Check 'recovery: saves intact after crashes' $ok "P1 save $([int]((Get-Item "$saves\Coop_Test_P1\$name.fos").Length / 1KB)) KB, P2 save $([int]((Get-Item "$saves\Coop_Test_P2\$name.fos").Length / 1KB)) KB (both loaded again above)"
foreach ($p in 1, 2) { DevAll $p @('console tgm') }
if ($Log) { SaveResults $Log }
