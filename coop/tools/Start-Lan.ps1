# Copyright (c) 2026 Skitzelles - part of COOP Fallout (fork of F4Multiplayer). GPL-3.0-or-later; see LICENSE.
# Network co-op: ONE game on this PC, full screen, joined to a game on another PC.
#   Start-Lan.ps1 -Role Host                        this PC hosts (Player 1, saves in Saves\Coop_P1)
#   Start-Lan.ps1 -Role Join -Address 192.168.1.20  this PC joins the host at that address (Player 2, Saves\Coop_P2)
#   Start-Lan.ps1 -Role Join -Check                 only checks this PC and the address, starts nothing
# Nothing in your Fallout 4 settings is changed, and nothing in Windows (firewall, network) is touched.
# Both PCs need the same Fallout 4 version (1.11.240), F4SE, the Address Library and this plugin build.
param(
    [Parameter(Mandatory)][ValidateSet('Host', 'Join')][string]$Role,
    [string]$Address,
    [int]$Player = 0,           # which player's saves to use; default 1 for Host, 2 for Join
    [switch]$Check
)
$ErrorActionPreference = 'Stop'
$game = & (Join-Path $PSScriptRoot 'Find-Fallout4.ps1')
$plugins = Join-Path $game 'Data\F4SE\Plugins'
$problems = @()
function Need([bool]$Ok, [string]$What) { if ($Ok) { "  ok       $What" } else { "  MISSING  $What"; $script:problems += $What } }

'Checking this PC:'
$version = (Get-Item (Join-Path $game 'Fallout4.exe')).VersionInfo.FileVersion
Need ($version -eq '1.11.240.0') "Fallout 4 version 1.11.240 (found $version) in $game"
Need (Test-Path (Join-Path $game 'f4se_loader.exe')) 'F4SE loader (f4se_loader.exe)'
Need (Test-Path (Join-Path $game 'f4se_1_11_240.dll')) 'F4SE for this game version (f4se_1_11_240.dll)'
Need (Test-Path (Join-Path $plugins 'version-1-11-240-0.bin')) 'Address Library (version-1-11-240-0.bin)'
Need (Test-Path (Join-Path $plugins 'F4Multiplayer.dll')) 'co-op plugin (F4Multiplayer.dll)'
foreach ($ini in 'F4Multiplayer.ini', 'F4Multiplayer.p1.ini', 'F4Multiplayer.p2.ini', 'F4Multiplayer.lan.ini') { Need (Test-Path (Join-Path $plugins $ini)) "settings file $ini" }
if (Test-Path (Join-Path $plugins 'F4Multiplayer.dll')) {
    $hash = (Get-FileHash (Join-Path $plugins 'F4Multiplayer.dll')).Hash
    "  plugin build: $($hash.Substring(0, 16))   <- must be the same on both PCs"
    $manifest = Join-Path (Split-Path $PSScriptRoot -Parent) 'MANIFEST.txt'
    if (Test-Path $manifest) { Need ((Get-Content $manifest -Raw) -match $hash) 'installed plugin matches this package (MANIFEST.txt)' }
}
if (Test-Path (Join-Path $plugins 'F4Multiplayer.lan.ini')) {
    $lan = Get-Content (Join-Path $plugins 'F4Multiplayer.lan.ini')
    Need ([bool]($lan -match '^\s*bLocalOnly\s*=\s*false')) 'network settings allow other PCs (bLocalOnly = false in F4Multiplayer.lan.ini)'
}
# Steam must be running AND signed in: started too early (right after the PC starts) the game closes at once.
function Test-SteamReady {
    $active = Get-ItemProperty 'HKCU:\Software\Valve\Steam\ActiveProcess' -ErrorAction SilentlyContinue
    [bool]((Get-Process steam -ErrorAction SilentlyContinue) -and $active -and $active.ActiveUser)
}
if (-not (Test-SteamReady) -and -not $Check) {
    '  ...      Steam is not ready yet - starting it and waiting (up to 2 minutes)'
    if (-not (Get-Process steam -ErrorAction SilentlyContinue)) { Start-Process 'steam://open/main' }
    foreach ($i in 1..60) { Start-Sleep -Seconds 2; if (Test-SteamReady) { Start-Sleep -Seconds 10; break } }
}
Need (Test-SteamReady) 'Steam is running and signed in'
if ($Player -eq 0) { $Player = if ($Role -eq 'Host') { 1 } else { 2 } }
$saves = Join-Path ([Environment]::GetFolderPath('MyDocuments')) "My Games\Fallout4\Saves\Coop_P$Player"
if (Test-Path $saves) { "  ok       Player $Player's saves: $((Get-ChildItem $saves -Filter *.fos).Count) in $saves" }
else { "  note     no saves yet for Player $Player in $saves (copy them from the other PC, or start a new game)" }

if ($Role -eq 'Join') {
    if (-not $Address -and -not $Check) { $Address = Read-Host "Host's address (shown on the host PC, e.g. 192.168.1.20)" }
    if ($Address) {
        if ($Address -notmatch '^[A-Za-z0-9\.\-:]+$') { throw "That does not look like an address: $Address" }
        $hostOnly = ($Address -split ':')[0]
        $reach = Test-Connection -TargetName $hostOnly -Count 1 -Quiet -ErrorAction SilentlyContinue
        "  $(if ($reach) { 'ok      ' } else { 'note    ' }) the host PC $(if ($reach) { 'answers' } else { 'does not answer' }) a ping at $hostOnly$(if (-not $reach) { ' (some PCs never answer pings; the game may still connect)' })"
    }
}
else {
    ''
    'This PC is the host. Tell the other player one of these addresses:'
    Get-NetIPAddress -AddressFamily IPv4 -ErrorAction SilentlyContinue |
        Where-Object { $_.IPAddress -notlike '127.*' -and $_.IPAddress -notlike '169.254.*' } |
        ForEach-Object { "   $($_.IPAddress)   ($($_.InterfaceAlias))" }
    'The first time, Windows asks whether Fallout 4 may accept connections: choose Allow (private networks).'
    'This script does not change the firewall for you.'
}
if ($problems.Count) { ''; "Not started: $($problems.Count) thing(s) missing (see above)."; if (-not $Check) { exit 1 }; return }
if ($Check) { ''; 'Everything needed is here.'; return }
if (Get-Process Fallout4 -ErrorAction SilentlyContinue) {
    'Fallout 4 is already running on this PC (a game left over from before, or one that never finished closing).'
    if ((Read-Host 'Close it and start the co-op game? Unsaved progress in that game is lost. (Y/N)') -notmatch '^[Yy]') { 'Not started.'; exit 1 }
    Get-Process Fallout4 -ErrorAction SilentlyContinue | ForEach-Object { $_.Kill() }
    Start-Sleep -Seconds 5
}
# Split-screen leaves half-height window settings behind when it did not end cleanly; put the normal ones back.
$splitScreen = Join-Path $PSScriptRoot 'Start-Coop.ps1'
if ((Test-Path $splitScreen) -and (Test-Path (Join-Path (Split-Path $PSScriptRoot -Parent) 'backups\launcher-state'))) { & $splitScreen -Restore }

$env:F4MP_PLAYER = "$Player"
$env:F4MP_MODE = 'lan'
# The host's own game joins itself; the plugin's host flag comes from the player file, so Player 2 hosting
# or Player 1 joining is expressed with these two overrides.
$env:F4MP_SERVER = if ($Role -eq 'Join') { $Address } else { $null }
$env:F4MP_HOST = if ($Role -eq 'Host') { '1' } else { '0' }
# Start it and make sure it stays up; one more try if it closes straight away.
$running = $false
foreach ($attempt in 1, 2) {
    Start-Process -FilePath (Join-Path $game 'f4se_loader.exe') -WorkingDirectory $game | Out-Null
    $proc = $null
    foreach ($i in 1..30) { Start-Sleep -Seconds 1; $proc = Get-Process Fallout4 -ErrorAction SilentlyContinue | Select-Object -First 1; if ($proc) { break } }
    if ($proc) { Start-Sleep -Seconds 20; $running = [bool](Get-Process Fallout4 -ErrorAction SilentlyContinue) }
    if ($running) { break }
    "Fallout 4 closed again right after starting (try $attempt of 2)."
    Start-Sleep -Seconds 10
}
$env:F4MP_PLAYER = $null; $env:F4MP_MODE = $null; $env:F4MP_SERVER = $null; $env:F4MP_HOST = $null
if (-not $running) {
    ''
    'Fallout 4 did not stay open. Check: Steam is signed in, and Fallout 4 starts normally from Steam.'
    $crash = Join-Path ([Environment]::GetFolderPath('MyDocuments')) "My Games\Fallout4\F4SE\F4Multiplayer_p${Player}_crash.log"
    if (Test-Path $crash) { 'Last lines of the crash log:'; Get-Content $crash -Tail 6 }
    exit 1
}
''
"Fallout 4 is starting as Player $Player ($Role). Load your co-op save with CONTINUE; the two games join automatically."
"If they do not: Documents\My Games\Fallout4\F4SE\F4Multiplayer_p$Player.log says why (see TROUBLESHOOTING.txt)."
