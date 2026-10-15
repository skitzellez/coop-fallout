# Copyright (c) 2026 Skitzelles - part of COOP Fallout (fork of F4Multiplayer). GPL-3.0-or-later; see LICENSE.
# Installs (or removes) the co-op files in the Fallout 4 folder. Nothing that shipped with the game is changed:
# every file this script adds is listed in backups\installed-files.txt and  -Uninstall  deletes exactly those.
#
# Needs two downloads in ..\downloads (Nexus Mods, free account):
#   F4SE 0.7.9            https://www.nexusmods.com/fallout4/mods/42147?tab=files   (f4se_0_07_09.7z)
#   Address Library       https://www.nexusmods.com/fallout4/mods/47327?tab=files   (the 1.11.240 file)
param([switch]$Uninstall, [switch]$PluginOnly)
$ErrorActionPreference = 'Stop'
$game = & (Join-Path $PSScriptRoot 'Find-Fallout4.ps1')
$root = Split-Path $PSScriptRoot -Parent
$list = Join-Path $root 'backups\installed-files.txt'
$sevenZip = 'C:\Program Files\7-Zip\7z.exe'

if (Get-Process Fallout4 -ErrorAction SilentlyContinue) { throw 'Close Fallout 4 first.' }
$installed = [System.Collections.Generic.List[string]]::new()
if (Test-Path $list) { $installed.AddRange([string[]](Get-Content $list)) }

if ($Uninstall) {
    foreach ($f in $installed) { if (Test-Path $f -PathType Leaf) { [IO.File]::Delete($f) } }
    foreach ($d in 'Data\F4SE\Plugins', 'Data\F4SE') { $p = Join-Path $game $d; if ((Test-Path $p) -and -not (Get-ChildItem $p -Force)) { [IO.Directory]::Delete($p) } }
    if (Test-Path $list) { [IO.File]::Delete($list) }
    "Removed $($installed.Count) co-op files. The game folder is back to what Steam installed."
    return
}

function Put([string]$Source, [string]$RelativeTarget) {
    $target = Join-Path $game $RelativeTarget
    if ((Test-Path $target) -and ($installed -notcontains $target)) { throw "$RelativeTarget already exists and was not installed by this script - not overwriting it." }
    New-Item -ItemType Directory -Force (Split-Path $target -Parent) | Out-Null
    Copy-Item $Source $target -Force
    if ($installed -notcontains $target) { $installed.Add($target) }
}

$exeVersion = (Get-Item (Join-Path $game 'Fallout4.exe')).VersionInfo.FileVersion
if ($exeVersion -ne '1.11.240.0') { throw "This build targets Fallout 4 1.11.240; installed is $exeVersion." }

if (-not $PluginOnly) {
    $downloads = Join-Path $root 'downloads'
    $f4se = Get-ChildItem $downloads -Filter 'f4se_0_07_09*.7z' -ErrorAction SilentlyContinue | Select-Object -First 1
    $address = Get-ChildItem $downloads -Include '*.zip', '*.7z', '*.bin' -Recurse -ErrorAction SilentlyContinue | Where-Object { $_.Name -match 'Address|version-1-11-240' } | Select-Object -First 1
    if (-not $f4se) { throw "F4SE 0.7.9 archive (f4se_0_07_09.7z) not found in $downloads" }
    if (-not $address) { throw "Address Library (1.11.240) not found in $downloads" }
    $work = Join-Path $root 'backups\unpack'
    if (Test-Path $work) { [IO.Directory]::Delete($work, $true) }
    & $sevenZip x $f4se.FullName "-o$work\f4se" -y | Out-Null
    $f4seRoot = (Get-ChildItem "$work\f4se" -Recurse -Filter 'f4se_loader.exe' | Select-Object -First 1).Directory
    if (-not $f4seRoot) { throw 'f4se_loader.exe not found in the F4SE archive' }
    Put (Join-Path $f4seRoot 'f4se_loader.exe') 'f4se_loader.exe'
    Get-ChildItem $f4seRoot -Filter 'f4se_*.dll' | ForEach-Object { Put $_.FullName $_.Name }
    if (Test-Path (Join-Path $f4seRoot 'Data')) {
        Get-ChildItem (Join-Path $f4seRoot 'Data') -Recurse -File | Where-Object { $_.Extension -eq '.pex' } | ForEach-Object {
            Put $_.FullName ('Data\' + $_.FullName.Substring((Join-Path $f4seRoot 'Data').Length + 1))
        }
    }
    if ($address.Extension -eq '.bin') { $bin = $address } else {
        & $sevenZip x $address.FullName "-o$work\address" -y | Out-Null
        $bin = Get-ChildItem "$work\address" -Recurse -Filter 'version-1-11-240-0.bin' | Select-Object -First 1
    }
    if (-not $bin) { throw 'version-1-11-240-0.bin not found in the Address Library download' }
    Put $bin.FullName 'Data\F4SE\Plugins\version-1-11-240-0.bin'
}

$build = Join-Path $root 'src\build\windows\x64\releasedbg'
Put (Join-Path $build 'F4Multiplayer.dll') 'Data\F4SE\Plugins\F4Multiplayer.dll'
Put (Join-Path $root 'src\dist\F4Multiplayer.ini') 'Data\F4SE\Plugins\F4Multiplayer.ini'
Put (Join-Path $root 'config\F4Multiplayer.p1.ini') 'Data\F4SE\Plugins\F4Multiplayer.p1.ini'
Put (Join-Path $root 'config\F4Multiplayer.p2.ini') 'Data\F4SE\Plugins\F4Multiplayer.p2.ini'
Put (Join-Path $root 'config\F4Multiplayer.lan.ini') 'Data\F4SE\Plugins\F4Multiplayer.lan.ini'
$installed | Set-Content $list
"Installed $($installed.Count) files (listed in $list)."
