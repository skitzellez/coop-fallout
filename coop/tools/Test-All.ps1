# Copyright (c) 2026 Skitzelles - part of COOP Fallout (fork of F4Multiplayer). GPL-3.0-or-later; see LICENSE.
# The whole automated suite, on disposable copies of the co-op saves. Results go to
# evidence\test-results.tsv (PASS / FAIL / UNVERIFIED, one line per check) and the console.
#   Test-All.ps1 [-Skip recovery,perf]
param([string[]]$Skip = @())
$t = $PSScriptRoot
$root = Split-Path $t -Parent
$log = Join-Path $root 'evidence\test-results.tsv'
"# COOP Fallout automated suite, $(Get-Date -Format s), plugin $((Get-FileHash (Join-Path $root 'src\build\windows\x64\releasedbg\F4Multiplayer.dll')).Hash.Substring(0, 12))" | Set-Content $log
. "$t\TestLib.ps1"
function Together { MoveTo 2 (PlayerPos 1) 300 200 50; Start-Sleep 6 }
# Every section starts from a fresh session on fresh copies of the saves, so one test cannot upset the next.
function Home { Get-Process Fallout4 -ErrorAction SilentlyContinue | ForEach-Object { Stop-Process -Id $_.Id -Confirm:$false }; Start-Sleep 4; & "$t\Start-TestSession.ps1" -FreshCopy | Out-Null; Together }
function Section([string]$Name, [scriptblock]$Body) {
    if ($Skip -contains $Name) { return }
    "`n=== $Name"
    try { & $Body } catch { Result "$Name (suite)" 'FAIL' "the test script stopped: $($_.Exception.Message)"; SaveResults $log; $script:Results.Clear() }
}

# 1-3: startup, identity, controller isolation
& "$t\Start-TestSession.ps1" -FreshCopy | Select-Object -Last 2
$ok = (Get-Process Fallout4 -ErrorAction SilentlyContinue).Count -eq 2 -and (Dev 1 'status') -match 'ingame=true' -and (Dev 2 'status') -match 'ingame=true'
Check 'startup: two games running and in the world' $ok "$((Get-Process Fallout4 -ErrorAction SilentlyContinue).Count) processes; P1 $((Dev 1 'status').Substring(0, 12)), P2 $((Dev 2 'status').Substring(0, 12))"
$n1 = Net 1; $n2 = Net 2
Check 'identity: each game is its own player in one session' ((Field $n1 ' id=(\d+)') -eq '1' -and (Field $n2 ' id=(\d+)') -eq '2' -and (Field $n1 'status=(\S+)') -eq 'joined' -and (Field $n2 'status=(\S+)') -eq 'joined') "P1 is player $(Field $n1 ' id=(\d+)') ($(Field $n1 'status=(\S+)'), hosting=$(Field $n1 'hosting=(\S+)')), P2 is player $(Field $n2 ' id=(\d+)') ($(Field $n2 'status=(\S+)')); load order $(Field $n1 'hash=(\S+)') / $(Field $n2 'hash=(\S+)')"
$a = PlayerPos 1; $b = PlayerPos 2
Dev 1 'pad 0 30000 0 0 0 0 0 1500' | Out-Null
Start-Sleep 2
$a2 = PlayerPos 1; $b2 = PlayerPos 2
Dev 2 'pad 0 30000 0 0 0 0 0 1500' | Out-Null
Start-Sleep 2
$a3 = PlayerPos 1; $b3 = PlayerPos 2
Check 'controllers: each pad moves only its own player (injected input)' ((Gap $a $a2) -gt 100 -and (Gap $b $b2) -lt 10 -and (Gap $b2 $b3) -gt 100 -and (Gap $a2 $a3) -lt 10) "pad 1: P1 moved $(Gap $a $a2), P2 moved $(Gap $b $b2); pad 2: P2 moved $(Gap $b2 $b3), P1 moved $(Gap $a2 $a3)"
$pad1 = Dev 1 'pad'; $pad2 = Dev 2 'pad'
Result 'controllers: physical devices' 'UNVERIFIED' "telemetry now: P1 Xbox pad present=$(Field $pad1 'xbox (\S+)'), P2 PlayStation pad present=$(Field $pad2 'hid (\S+)') ($(Field $pad2 'hid \S+ \((.*?)\)')); real button presses need a person - see MANUAL-CONTROLLER-CHECK.md"
Together
# 4: world sync - players see each other, doors
$s1 = Field (Net 1) "players: (\[.*?\])"; $s2 = Field (Net 2) "players: (\[.*?\])"
Check 'world: players see each other at the same place' ($s1 -match 'puppet=FF' -and $s2 -match 'puppet=FF') "P1 sees $($s1.Substring(0, [Math]::Min(70, $s1.Length))); P2 sees $($s2.Substring(0, [Math]::Min(70, $s2.Length)))"
SaveResults $log; $script:Results.Clear()

Section 'spawned' { & "$t\Test-Spawned.ps1" -Owner 1 -Log $log }
Section 'spawned' { Home; & "$t\Test-Spawned.ps1" -Owner 2 -Log $log }
Section 'lifecycle' { Home; & "$t\Test-SpawnedLifecycle.ps1" -Log $log }
Section 'creatures' { Home; & "$t\Test-Creatures.ps1" -Log $log }
Section 'menus' { Home; & "$t\Test-Menus.ps1" -Log $log }
Section 'players' { Home; & "$t\Test-Players.ps1" -Log $log }
Section 'encounter' { Home; & "$t\Test-Encounter.ps1" -Log $log }
Section 'doors' {
    Home
    foreach ($p in 1, 2) { DevAll $p @('console coc ConcordMuseum01') }
    Start-Sleep 35
    function DoorState([int]$Player, [string]$Ref) { Field (Dev $Player 'doors') "$Ref '[^']*' open=(\S+)" }
    foreach ($case in @(1, '00081113'), @(2, '000212CF')) {
        $by = $case[0]; $door = $case[1]; $before = DoorState (3 - $by) $door
        Dev $by "console $door.activate player" | Out-Null
        $ok = WaitUntil { (DoorState 1 $door) -eq (DoorState 2 $door) -and (DoorState (3 - $by) $door) -ne $before } 10
        Check "doors: P$by uses a door, the other game follows" $ok "door $door in P$(3 - $by)'s game: $before -> $(DoorState (3 - $by) $door); P$by's: $(DoorState $by $door)"
    }
    Check 'transitions: both inside the same interior see each other' ((Field (Net 1) 'players: (\[.*?\])') -match 'puppet=FF') "P1 sees $((Field (Net 1) 'players: (\[.*?\])').Substring(0, 60))"
    DevAll 1 @('console coc ConcordExt')
    Start-Sleep 30
    Check 'transitions: one outside, one inside - no stand-in shown across the door' ((Field (Net 1) 'players: (\[.*?\])') -notmatch 'puppet=FF') "P1 (outside) sees $((Field (Net 1) 'players: (\[.*?\])').Substring(0, 60))"
    DevAll 2 @('console coc ConcordExt')
    Start-Sleep 30
    Together
    Check 'transitions: together again outside' ((Field (Net 1) 'players: (\[.*?\])') -match 'puppet=FF' -and (Field (Net 2) 'players: (\[.*?\])') -match 'puppet=FF') 'both stand-ins present after leaving the building'
    SaveResults $log; $script:Results.Clear()
}
Section 'saveload' { Home; & "$t\Test-SaveLoad.ps1" -Log $log }
Section 'perf' { Home; & "$t\Test-Perf.ps1" -Seconds 60 -Log $log; & "$t\Test-Perf.ps1" -Seconds 45 -Combat -Log $log }
Section 'recovery' { Home; & "$t\Test-Recovery.ps1" -Log $log }
Section 'shutdown' {
    $ids = @(Get-Process Fallout4 -ErrorAction SilentlyContinue | ForEach-Object Id)
    foreach ($p in 1, 2) { DevAll $p @('console qqq') }
    $closed = WaitUntil { -not (Get-Process Fallout4 -ErrorAction SilentlyContinue) } 30
    Check 'shutdown: both games quit cleanly' $closed "processes left: $((Get-Process Fallout4 -ErrorAction SilentlyContinue | Measure-Object).Count)"
    & "$t\Start-Coop.ps1" -Restore | Out-Null
    $prefs = Get-Content (Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'My Games\Fallout4\Fallout4Prefs.ini')
    Check 'shutdown: normal Fallout 4 settings restored' (($prefs | Select-String '^bFull Screen=1') -and -not (Test-Path (Join-Path $root 'backups\launcher-state\Fallout4Prefs.ini'))) "$(($prefs | Select-String '^(iSize H|bFull Screen|bBorderless)').Line -join ', ')"
    SaveResults $log; $script:Results.Clear()
}
"`n=== summary"
$lines = Get-Content $log | Where-Object { $_ -notmatch '^#' }
foreach ($status in 'PASS', 'FAIL', 'UNVERIFIED') { "{0,-10} {1}" -f $status, @($lines | Where-Object { $_ -like "$status`t*" }).Count }
$lines | Where-Object { $_ -notlike "PASS`t*" } | ForEach-Object { $_ -replace "`t", ' | ' }
