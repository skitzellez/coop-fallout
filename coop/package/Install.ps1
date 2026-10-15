# Copyright (c) 2026 Skitzelles - part of COOP Fallout (fork of F4Multiplayer). GPL-3.0-or-later; see LICENSE.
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
