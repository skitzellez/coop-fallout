# Copyright (c) 2026 Skitzelles - part of COOP Fallout (fork of F4Multiplayer). GPL-3.0-or-later; see LICENSE.
# Fallout 4 split-screen launcher: two game instances, top half = Player 1, bottom half = Player 2.
# Your normal settings are backed up on start and restored by  Start-Coop.ps1 -Restore  (or automatically on -Wait).
param(
    [int]$Players = 2,
    [switch]$Vanilla,          # launch Fallout4.exe directly (no F4SE) - compatibility test only
    [switch]$Restore,          # put the original INI files back and exit
    [switch]$Wait,             # stay open until both games close, then restore settings
    [switch]$Test,             # automated tests: saves go to Saves\Coop_Test_P<n>, not the players' folders
    [int]$Width = 0, [int]$Height = 0
)
$ErrorActionPreference = 'Stop'
$game = & (Join-Path $PSScriptRoot 'Find-Fallout4.ps1')
$docs = Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'My Games\Fallout4'
$root = Split-Path $PSScriptRoot -Parent
$state = Join-Path $root 'backups\launcher-state'
$prefs = Join-Path $docs 'Fallout4Prefs.ini'
$custom = Join-Path $docs 'Fallout4Custom.ini'

Add-Type @'
using System; using System.Runtime.InteropServices;
public class CoopWin {
  [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h, IntPtr after, int x, int y, int w, int hh, uint flags);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern int GetSystemMetrics(int i);
  [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
}
'@
[void][CoopWin]::SetProcessDPIAware()

function Restore-Settings {
    if (-not (Test-Path $state)) { return }
    if (Test-Path "$state\Fallout4Prefs.ini") { Copy-Item "$state\Fallout4Prefs.ini" $prefs -Force }
    if (Test-Path "$state\Fallout4Custom.ini") { Copy-Item "$state\Fallout4Custom.ini" $custom -Force }
    elseif (Test-Path "$state\no-custom.flag") { if (Test-Path $custom) { [IO.File]::Delete($custom) } }
    [IO.Directory]::Delete($state, $true)
    'Original Fallout 4 settings restored.'
}
function Set-Ini([string]$Path, [string]$Section, [hashtable]$Values) {
    $lines = [System.Collections.Generic.List[string]]::new()
    if (Test-Path $Path) { $lines.AddRange([string[]](Get-Content $Path)) }
    $start = -1
    for ($i = 0; $i -lt $lines.Count; $i++) { if ($lines[$i].Trim() -ieq "[$Section]") { $start = $i; break } }
    if ($start -lt 0) { $lines.Add("[$Section]"); $start = $lines.Count - 1 }
    foreach ($k in $Values.Keys) {
        $found = $false
        for ($i = $start + 1; $i -lt $lines.Count -and -not $lines[$i].StartsWith('['); $i++) {
            if ($lines[$i] -match "^\s*$([regex]::Escape($k))\s*=") { $lines[$i] = "$k=$($Values[$k])"; $found = $true; break }
        }
        if (-not $found) { $lines.Insert($start + 1, "$k=$($Values[$k])") }
    }
    Set-Content $Path $lines -Encoding ASCII
}

if ($Restore) { Restore-Settings; return }
if (Get-Process Fallout4 -ErrorAction SilentlyContinue) { throw 'Fallout 4 is already running - close it first.' }
if (-not (Get-Process steam -ErrorAction SilentlyContinue)) { throw 'Start Steam first (the game needs it running).' }

$screenW = if ($Width) { $Width } else { [CoopWin]::GetSystemMetrics(0) }
$screenH = if ($Height) { $Height } else { [CoopWin]::GetSystemMetrics(1) }
$viewH = [int]($screenH / $Players)

# --- settings shared by both instances (same render size, windowed, keep running without focus)
if (-not (Test-Path $state)) {
    New-Item -ItemType Directory -Force $state | Out-Null
    Copy-Item $prefs $state
    if (Test-Path $custom) { Copy-Item $custom $state } else { New-Item "$state\no-custom.flag" -ItemType File | Out-Null }
}
Set-Ini $prefs 'Display' @{ 'bFull Screen' = 0; 'bBorderless' = 1; 'iSize W' = $screenW; 'iSize H' = $viewH; 'iLocation X' = 0; 'iLocation Y' = 0 }
Set-Ini $custom 'General' @{ 'bAlwaysActive' = 1; 'sIntroSequence' = ''; 'fChancesToPlayAlternateIntro' = 0; 'uMainMenuDelayBeforeAllowSkip' = 0 }
Set-Ini $custom 'Display' @{ 'iLocation X' = 0; 'iLocation Y' = 0 }

$exe = if ($Vanilla) { Join-Path $game 'Fallout4.exe' } else { Join-Path $game 'f4se_loader.exe' }
if (-not (Test-Path $exe)) { throw "$exe not found" }
if (-not (Test-Path (Join-Path $game 'steam_appid.txt'))) { '377160' | Set-Content (Join-Path $game 'steam_appid.txt') -Encoding ASCII -NoNewline; Add-Content (Join-Path $root 'backups\installed-files.txt') (Join-Path $game 'steam_appid.txt') }

# Fallout 4 refuses to start while a window of class "Fallout4" already exists, so every instance is
# started before the first one has created its window.
$f4se = Join-Path $docs 'F4SE'
function Start-Games {
    Get-ChildItem $f4se -Filter 'F4Multiplayer_p*.pid' -ErrorAction SilentlyContinue | ForEach-Object { [IO.File]::Delete($_.FullName) }
    $before = @(Get-Process Fallout4 -ErrorAction SilentlyContinue | ForEach-Object Id)
    for ($n = 1; $n -le $Players; $n++) {
        $env:F4MP_PLAYER = "$n"                  # read by the plugin: which player this instance is
        $env:F4MP_TEST = if ($Test) { '1' } else { $null }
        Start-Process -FilePath $exe -WorkingDirectory $game | Out-Null
        Start-Sleep -Milliseconds 300
    }
    $env:F4MP_PLAYER = $null
    $found = @()
    foreach ($i in 1..120) {
        Start-Sleep -Seconds 1
        $found = @(Get-Process Fallout4 -ErrorAction SilentlyContinue | Where-Object { $before -notcontains $_.Id -and $_.MainWindowHandle -ne 0 } | Sort-Object StartTime)
        if ($found.Count -ge $Players) { break }
        if ($i -gt 45 -and $found.Count -ge 1 -and @(Get-Process Fallout4 -ErrorAction SilentlyContinue).Count -lt $Players) { break }
    }
    if ($Vanilla -or $found.Count -lt $Players) { return $found }
    # Which process is which player: each copy's plugin writes its process id to F4Multiplayer_p<n>.pid.
    $ordered = @()
    for ($n = 1; $n -le $Players; $n++) {
        $pidFile = Join-Path $f4se "F4Multiplayer_p$n.pid"
        foreach ($i in 1..20) { if (Test-Path $pidFile) { break }; Start-Sleep -Milliseconds 500 }
        $id = if (Test-Path $pidFile) { [int](Get-Content $pidFile -Raw) } else { 0 }
        $ordered += @($found | Where-Object Id -eq $id)
    }
    if ($ordered.Count -eq $Players) { return $ordered }
    return $found
}
function Test-Alive([int]$Player) {
    # "alive" returns a counter the game bumps every frame, answered without involving the game's main
    # thread (commands that need the main thread can stall a game that is still on its title screen).
    try {
        $a = [uint64](& (Join-Path $PSScriptRoot 'devctl.ps1') $Player alive 2>$null | Select-Object -Last 1)
        Start-Sleep -Milliseconds 700
        $b = [uint64](& (Join-Path $PSScriptRoot 'devctl.ps1') $Player alive 2>$null | Select-Object -Last 1)
        return $b -gt $a
    } catch { return $false }
}

$procs = @()
foreach ($attempt in 1..3) {
    $procs = @(Start-Games)
    "game windows: $($procs.Count) of $Players"
    for ($n = 1; $n -le $procs.Count; $n++) {
        $y = ($n - 1) * $viewH
        # Always on top: a copy of the game that is completely covered by another window stops updating,
        # and this also keeps the taskbar from covering the lower view.
        [void][CoopWin]::SetWindowPos($procs[$n - 1].MainWindowHandle, [IntPtr](-1), 0, $y, $screenW, $viewH, 0x0040)
        "Player ${n}: pid $($procs[$n - 1].Id) at 0,$y ${screenW}x$viewH"
    }
    if ($Vanilla) { break }
    # Occasionally a copy hangs while starting; start over when one does not come alive.
    $alive = $procs.Count -eq $Players
    for ($n = 1; $alive -and $n -le $Players; $n++) {
        $ok = $false
        foreach ($i in 1..25) { if (Test-Alive $n) { $ok = $true; break }; Start-Sleep -Seconds 2 }
        $alive = $ok
    }
    # The hang seen so far sets in a few seconds after the title screen appears: look again.
    if ($alive) { Start-Sleep -Seconds 12; for ($n = 1; $alive -and $n -le $Players; $n++) { $alive = (Test-Alive $n) -or (Test-Alive $n) } }
    if ($alive) { break }
    "A game did not start properly (attempt $attempt) - restarting both."
    Get-Process Fallout4 -ErrorAction SilentlyContinue | ForEach-Object { $_.Kill() }
    Start-Sleep -Seconds 5
}
if ($procs.Count -ge 1) { [void][CoopWin]::SetForegroundWindow($procs[0].MainWindowHandle) }
$procs | ForEach-Object Id | Set-Content (Join-Path $root 'backups\launcher-pids.txt')
if ($Wait) {
    $procs | ForEach-Object { $_.WaitForExit() }
    Restore-Settings
}
