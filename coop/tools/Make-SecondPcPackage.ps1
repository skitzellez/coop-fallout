# Copyright (c) 2026 Skitzelles - part of COOP Fallout (fork of F4Multiplayer). GPL-3.0-or-later; see LICENSE.
# Builds dist\COOP-Fallout-SecondPC: everything a second PC needs for network co-op, for your own use
# (copy the folder over on a USB stick). The second PC needs its own Steam copy of Fallout 4, version 1.11.240.
# Nothing from the game itself is included.
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$out = Join-Path $root 'dist\COOP-Fallout-SecondPC'
# Kept from the previous package: Player 2's saves and the hand-written set-up notes.
$keep = Join-Path $root 'dist\_keep'
if (Test-Path $keep) { [IO.Directory]::Delete($keep, $true) }
New-Item -ItemType Directory -Force $keep | Out-Null
foreach ($item in 'Coop_P2', 'PASTE-INTO-CLAUDE-CODE.txt') { if (Test-Path (Join-Path $out $item)) { Move-Item (Join-Path $out $item) $keep } }
if (Test-Path $out) { [IO.Directory]::Delete($out, $true) }
New-Item -ItemType Directory -Force "$out\files", "$out\downloads", "$out\tools" | Out-Null
Copy-Item (Join-Path $root 'src\build\windows\x64\releasedbg\F4Multiplayer.dll') "$out\files\"
Copy-Item (Join-Path $root 'src\dist\F4Multiplayer.ini') "$out\files\"
Copy-Item (Join-Path $root 'config\F4Multiplayer.*.ini') "$out\files\"
Copy-Item (Join-Path $root 'downloads\*') "$out\downloads\" -ErrorAction SilentlyContinue
Copy-Item (Join-Path $PSScriptRoot 'Find-Fallout4.ps1'), (Join-Path $PSScriptRoot 'Start-Lan.ps1'), (Join-Path $PSScriptRoot 'devctl.ps1'), (Join-Path $PSScriptRoot 'Fix-Character.ps1') "$out\tools\"
Copy-Item (Join-Path $root 'src\LICENSE') "$out\LICENSE-F4Multiplayer.txt"
if (Test-Path (Join-Path $root 'MANUAL-CONTROLLER-CHECK.md')) { Copy-Item (Join-Path $root 'MANUAL-CONTROLLER-CHECK.md') "$out\" }

@'
# Installs (or with -Uninstall removes) the co-op files in this PC's Fallout 4 folder. Only adds files:
# nothing that Steam installed is changed, and -Uninstall deletes exactly what this script added
# (listed in installed-files.txt next to it).
param([switch]$Uninstall)
$ErrorActionPreference = 'Stop'
$here = $PSScriptRoot
$game = & (Join-Path $here 'tools\Find-Fallout4.ps1')
$list = Join-Path $here 'installed-files.txt'
if (Get-Process Fallout4 -ErrorAction SilentlyContinue) { throw 'Close Fallout 4 first.' }
$installed = [System.Collections.Generic.List[string]]::new()
if (Test-Path $list) { $installed.AddRange([string[]](Get-Content $list)) }
if ($Uninstall) {
    foreach ($f in $installed) { if (Test-Path $f -PathType Leaf) { [IO.File]::Delete($f) } }
    if (Test-Path $list) { [IO.File]::Delete($list) }
    "Removed $($installed.Count) co-op files. The game folder is back to what Steam installed."; return
}
$version = (Get-Item (Join-Path $game 'Fallout4.exe')).VersionInfo.FileVersion
if ($version -ne '1.11.240.0') { throw "This build needs Fallout 4 1.11.240; this PC has $version. Update the game in Steam (or wait for a build for $version)." }
function Put([string]$Source, [string]$Relative) {
    $target = Join-Path $game $Relative
    # The co-op plugin's own files (F4Multiplayer.*) are always replaced: that is how an update is installed.
    $own = (Split-Path $target -Leaf) -like 'F4Multiplayer.*'
    if ((Test-Path $target) -and -not $own -and ($installed -notcontains $target)) { throw "$Relative already exists and was not installed by this script - not overwriting it. (Another mod manager's copy? Remove it first.)" }
    New-Item -ItemType Directory -Force (Split-Path $target -Parent) | Out-Null
    Copy-Item $Source $target -Force
    if ($installed -notcontains $target) { $installed.Add($target) }
}
$sevenZip = 'C:\Program Files\7-Zip\7z.exe'
$f4se = Get-ChildItem (Join-Path $here 'downloads') -Filter 'f4se_0_07_09*.7z' -ErrorAction SilentlyContinue | Select-Object -First 1
$address = Get-ChildItem (Join-Path $here 'downloads') -Include '*.zip', '*.bin' -Recurse -ErrorAction SilentlyContinue | Where-Object Name -match 'Address|version-1-11-240' | Select-Object -First 1
if (-not (Test-Path (Join-Path $game 'f4se_loader.exe'))) {
    if (-not $f4se) { throw 'Put the F4SE 0.7.9 download (f4se_0_07_09.7z, nexusmods.com/fallout4/mods/42147) in the downloads folder.' }
    if (-not (Test-Path $sevenZip)) { throw 'Install 7-Zip (7-zip.org) to unpack F4SE, or unpack f4se_loader.exe, f4se_1_11_240.dll and Data\Scripts into the Fallout 4 folder yourself and run this again.' }
    $work = Join-Path $env:TEMP 'coop-f4se'
    & $sevenZip x $f4se.FullName "-o$work" -y | Out-Null
    $src = (Get-ChildItem $work -Recurse -Filter 'f4se_loader.exe' | Select-Object -First 1).Directory
    Put (Join-Path $src 'f4se_loader.exe') 'f4se_loader.exe'
    Get-ChildItem $src -Filter 'f4se_*.dll' | ForEach-Object { Put $_.FullName $_.Name }
    Get-ChildItem (Join-Path $src 'Data') -Recurse -Filter *.pex | ForEach-Object { Put $_.FullName ('Data\' + $_.FullName.Substring((Join-Path $src 'Data').Length + 1)) }
}
if (-not (Test-Path (Join-Path $game 'Data\F4SE\Plugins\version-1-11-240-0.bin'))) {
    if (-not $address) { throw 'Put the Address Library download for 1.11.240 (nexusmods.com/fallout4/mods/47327) in the downloads folder.' }
    if ($address.Extension -eq '.bin') { Put $address.FullName 'Data\F4SE\Plugins\version-1-11-240-0.bin' }
    else {
        $work = Join-Path $env:TEMP 'coop-address'
        Expand-Archive $address.FullName $work -Force
        Put (Get-ChildItem $work -Recurse -Filter 'version-1-11-240-0.bin' | Select-Object -First 1).FullName 'Data\F4SE\Plugins\version-1-11-240-0.bin'
    }
}
Get-ChildItem (Join-Path $here 'files') | ForEach-Object { Put $_.FullName ('Data\F4SE\Plugins\' + $_.Name) }
$installed | Set-Content $list
"Installed $($installed.Count) files into $game"
''
& (Join-Path $here 'tools\Start-Lan.ps1') -Role Join -Check
'@ | Set-Content "$out\Install.ps1" -Encoding UTF8

function Cmd([string]$Name, [string]$Arguments) {
    "@echo off`r`npwsh -NoProfile -ExecutionPolicy Bypass -File $Arguments || powershell -NoProfile -ExecutionPolicy Bypass -File $Arguments`r`npause" | Set-Content (Join-Path $out $Name) -Encoding ASCII
}
Cmd '1 - Install.cmd' '"%~dp0Install.ps1"'
Cmd '2 - Join the other PC.cmd' '"%~dp0tools\Start-Lan.ps1" -Role Join'
Cmd 'Check this PC.cmd' '"%~dp0tools\Start-Lan.ps1" -Role Join -Check'
Cmd 'Host from this PC instead.cmd' '"%~dp0tools\Start-Lan.ps1" -Role Host -Player 2'
Cmd 'Uninstall.cmd' '"%~dp0Install.ps1" -Uninstall'
Cmd 'Fix my character (no gun or Pip-Boy).cmd' '"%~dp0tools\Fix-Character.ps1"'

@'
COOP Fallout - second PC
========================
What this PC needs first (not in this folder, you get them yourself):
  - Steam, with Fallout 4 owned by the account used on this PC, installed, started once,
    and at version 1.11.240 (the same as the first PC).
  - 7-Zip (7-zip.org), only to unpack F4SE during installation.
In the downloads folder (already here if they were on the first PC; otherwise from Nexus Mods, free account):
  - F4SE 0.7.9          f4se_0_07_09.7z                 nexusmods.com/fallout4/mods/42147
  - Address Library     the file for 1.11.240           nexusmods.com/fallout4/mods/47327

Install
  1. Run "1 - Install.cmd". It adds F4SE, the Address Library and the co-op plugin to the Fallout 4 folder
     and then checks the PC. Nothing Steam installed is changed.
  2. Player 2's saves: copy the folder  Documents\My Games\Fallout4\Saves\Coop_P2  from the first PC
     to the same place on this PC (create Saves if it is not there yet). Copy, do not move: the first PC
     keeps its own for split-screen.
  3. Controller: plug in or pair whatever this player uses (Xbox, DualSense or DualShock 4). On a PC with one
     game it gets every controller, and keyboard and mouse work too.

Play
  4. On the first PC start "COOP Fallout - Host (network)". It shows that PC's address, and the first time
     Windows asks whether Fallout 4 may accept connections - choose Allow for private networks.
  5. Here, start Steam, then run "2 - Join the other PC.cmd" and type that address.
  6. In each game: CONTINUE. The two games join by themselves ("Multiplayer: connected" top left).

Updating (this PC already has an older co-op build)
  - BOTH PCs must run the same build, or the join is refused with a "version" message.
  - Close Fallout 4, put this folder on the Desktop in place of the old one, run "1 - Install.cmd".
    It replaces the co-op plugin and its settings; F4SE, the Address Library and your saves are left alone.
    Do NOT copy the Coop_P2 saves again if this PC already has them.

What the host decides for everyone
  - Difficulty: the host changes it in the normal Settings > Gameplay menu; this PC's game follows within
    seconds and is put back if changed here. (Survival is not switched automatically.)
  - Kill XP: every player gets the full XP of the other's kills (fXpShare = 1 in the HOST's F4Multiplayer.ini).
  - Friendly fire, shared story, knocked-down-instead-of-dead: the host's F4Multiplayer.ini.

No gun, no Pip-Boy
  - A character that left Vault 111 without the opening being played through has no Pip-Boy and cannot
    draw a weapon. The game now repairs that by itself about 20 seconds after you are in the world
    ("Multiplayer: ... unlocked" top left). To do it at once: "Fix my character (no gun or Pip-Boy).cmd".
    It does not hand out weapons: pick one up, or take one from the other player's container.

Going back
  - "Uninstall.cmd" removes every file "1 - Install.cmd" added (they are listed in installed-files.txt).
  - Your saves in Coop_P2 are ordinary Fallout 4 saves and stay where they are.
  - To go back to an earlier plugin build: Uninstall, replace this folder with the earlier package, Install.

MANIFEST.txt lists every file in this package with its checksum; both PCs must have the same plugin build.
TROUBLESHOOTING.txt covers what can go wrong.
'@ | Set-Content "$out\README.txt" -Encoding UTF8

@'
COOP Fallout - when the two PCs do not connect
===============================================
Where to look: Documents\My Games\Fallout4\F4SE\F4Multiplayer_p1.log (host) and ..._p2.log (joining PC).

"Check this PC.cmd" lists anything missing on this PC.

Nothing happens after CONTINUE, no "Multiplayer: connected"
  - The host's game must be in the world (past its own CONTINUE) before the other can join.
  - Host PC: when Fallout 4 first hosted, Windows asked about the firewall. If that was answered "Cancel",
    the host cannot be reached. Windows Security > Firewall > Allow an app: tick Fallout4 for Private.
    (This is yours to decide; no script here changes the firewall.)
  - Both PCs must be on the same network (same router), and that network set to "Private" in Windows.
  - Wrong address: use the one the host window printed for the adapter both PCs share (usually 192.168.x.x).
  - Guest Wi-Fi networks often block PCs from seeing each other.

"Multiplayer: ..." message with a reason
  - "different mods" / load order: both PCs need the same Fallout 4 version and the same add-ons
    (Creation Club content included). The log line "load order hash" must match on both.
  - "version": the two PCs have different plugin builds. Compare "plugin build" in "Check this PC" with the
    first PC, and copy this package again from the first PC.
  - "full" or "password": see F4Multiplayer.ini on the host (iMaxPlayers, sPassword).

The game does not start at all
  - Start Steam first. Start Fallout 4 once normally through Steam on a new PC before using this.
  - After a Fallout 4 update the version is no longer 1.11.240: F4SE, the Address Library and this plugin
    must all match the game version. Do not update one PC only.

Connected, but the other player rubber-bands or enemies jump
  - Wi-Fi with poor signal. The plugin's dev line "rtt" is the round trip in milliseconds; on a home
    network it should be under 10. Use a cable for at least one PC if you can.

Controller does nothing
  - With one game per PC, any controller works. A DualSense must be on (light bar lit) before pressing
    CONTINUE; see MANUAL-CONTROLLER-CHECK.md.

Over the internet (not needed at home)
  - The host forwards UDP port 7779 on the router to the host PC, or both PCs join the same VPN
    (Tailscale, ZeroTier, Hamachi) and use the VPN address. Neither is set up by this package.
'@ | Set-Content "$out\TROUBLESHOOTING.txt" -Encoding UTF8

foreach ($item in Get-ChildItem $keep) { Move-Item $item.FullName $out }
[IO.Directory]::Delete($keep, $true)
# The set-up notes quote the plugin build: keep it current.
$notes = Join-Path $out 'PASTE-INTO-CLAUDE-CODE.txt'
if (Test-Path $notes) {
    $build = (Get-FileHash "$out\files\F4Multiplayer.dll").Hash.Substring(0, 16)
    ((Get-Content $notes -Raw) -replace '\b[0-9A-F]{16}\b', $build) | Set-Content $notes -Encoding UTF8 -NoNewline
}
$commit = (& git -C (Join-Path $root 'src') rev-parse --short HEAD 2>$null)
$dirty = [bool](& git -C (Join-Path $root 'src') status --short 2>$null)
$manifest = @("COOP Fallout second-PC package", "built $(Get-Date -Format s) from source commit $commit$(if ($dirty) { ' + uncommitted changes' })", "for Fallout 4 1.11.240.0, F4SE 0.7.9, protocol version $((Select-String -Path (Join-Path $root 'src\common\Protocol.h') -Pattern 'VERSION = (\d+)').Matches[0].Groups[1].Value)", '', 'SHA256                                                            bytes  file')
Get-ChildItem $out -Recurse -File | Where-Object { $_.FullName -notlike "$out\Coop_P2\*" -and $_.Name -ne 'PASTE-INTO-CLAUDE-CODE.txt' } | Sort-Object FullName | ForEach-Object { $manifest += '{0}  {1,9}  {2}' -f (Get-FileHash $_.FullName).Hash, $_.Length, $_.FullName.Substring($out.Length + 1) }
$manifest | Set-Content "$out\MANIFEST.txt" -Encoding UTF8
"package: $out"
Get-Content "$out\MANIFEST.txt" | Select-Object -First 3
Get-ChildItem $out -Recurse -File | ForEach-Object { '{0,10}  {1}' -f $_.Length, $_.FullName.Substring($out.Length + 1) }
