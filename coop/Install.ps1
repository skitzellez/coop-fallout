# COOP Fallout: installs (or with -Uninstall removes) everything co-op needs in this PC's Fallout 4 folder.
# Nothing Steam installed is changed. Every file added is listed in Documents\My Games\Fallout4\F4SE\coop-installed.txt.
param([switch]$Uninstall)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'Common.ps1')
$here = Split-Path $PSScriptRoot -Parent
$game = Find-Fallout4
$data = Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'My Games\Fallout4\F4SE'
New-Item -ItemType Directory -Force $data | Out-Null
$list = Join-Path $data 'coop-installed.txt'
if (Get-Process Fallout4 -ErrorAction SilentlyContinue | Where-Object { -not $_.HasExited }) { throw 'Close Fallout 4 first.' }
$installed = [System.Collections.Generic.List[string]]::new()
if (Test-Path $list) { $installed.AddRange([string[]]@(Get-Content $list)) }

if ($Uninstall) {
    foreach ($f in $installed) { if (Test-Path -LiteralPath $f -PathType Leaf) { [IO.File]::Delete($f) } }
    if (Test-Path $list) { [IO.File]::Delete($list) }
    "Removed $($installed.Count) co-op files. Your saves and settings were not touched."
    return
}
$version = (Get-Item (Join-Path $game 'Fallout4.exe')).VersionInfo.FileVersion
if ($version -ne '1.11.240.0') { throw "This needs Fallout 4 1.11.240. This PC has $version. Update the game in Steam, then run this again." }

function Put([string]$Source, [string]$Relative) {
    $target = Join-Path $game $Relative
    New-Item -ItemType Directory -Force (Split-Path $target -Parent) | Out-Null
    Copy-Item -LiteralPath $Source $target -Force
    if ($installed -notcontains $target) { $installed.Add($target) }
}
$plugins = Join-Path $game 'Data\F4SE\Plugins'

# Two co-op mods at once fight over the same characters: another one is moved aside, not deleted.
$aside = Join-Path $data "moved-aside-$(Get-Date -Format yyyyMMdd-HHmmss)"
$others = @(Get-ChildItem $plugins -Filter 'F4MPClient*' -File -ErrorAction SilentlyContinue)
# Settings of our October version mean other things in this one: kept aside too, and written fresh.
$others += @(Get-ChildItem $plugins -Filter 'F4Multiplayer*.ini' -File -ErrorAction SilentlyContinue | Where-Object { Select-String -LiteralPath $_.FullName -Pattern '^\s*(bLocalOnly|bFakeFocus|sInput)\s*=' -Quiet })
$others += @(Get-ChildItem $plugins -Filter 'F4Multiplayer.lan.ini' -File -ErrorAction SilentlyContinue)
foreach ($o in $others | Sort-Object FullName -Unique) {
    New-Item -ItemType Directory -Force $aside | Out-Null
    Move-Item -LiteralPath $o.FullName $aside
    "Moved aside (kept in $aside): $($o.Name)"
}

# F4SE and the Address Library, when they are not there yet. Windows' own tar unpacks both.
$downloads = Join-Path $here 'downloads'
if (-not (Test-Path (Join-Path $game 'f4se_loader.exe')) -or -not (Test-Path (Join-Path $game 'f4se_1_11_240.dll'))) {
    $archive = Get-ChildItem $downloads -File -ErrorAction SilentlyContinue | Where-Object { $_.Name -match 'f4se' -and $_.Extension -in '.7z', '.zip' } | Sort-Object LastWriteTime -Descending | Select-Object -First 1
    if (-not $archive) { throw 'F4SE 0.7.9 is missing. Download it from nexusmods.com/fallout4/mods/42147, put the file in the downloads folder as it is, and run this again.' }
    $work = Join-Path $env:TEMP "coop-f4se-$PID"
    New-Item -ItemType Directory -Force $work | Out-Null
    & "$env:SystemRoot\System32\tar.exe" -xf $archive.FullName -C $work
    $loader = Get-ChildItem $work -Recurse -Filter 'f4se_loader.exe' | Select-Object -First 1
    if (-not $loader) { throw 'Windows could not unpack F4SE. Unpack f4se_loader.exe and f4se_1_11_240.dll into the Fallout 4 folder yourself and run this again.' }
    if (-not (Test-Path (Join-Path $loader.DirectoryName 'f4se_1_11_240.dll'))) { throw "$($archive.Name) is not for Fallout 4 1.11.240. Download F4SE 0.7.9 and run this again." }
    Put $loader.FullName 'f4se_loader.exe'
    Get-ChildItem $loader.DirectoryName -Filter 'f4se_*.dll' | ForEach-Object { Put $_.FullName $_.Name }
    $scripts = Join-Path $loader.DirectoryName 'Data'
    if (Test-Path $scripts) { Get-ChildItem $scripts -Recurse -File -Filter '*.pex' | ForEach-Object { Put $_.FullName ('Data\' + $_.FullName.Substring($scripts.Length + 1)) } }
    Remove-Item -Recurse -Force $work
}
if (-not (Test-Path (Join-Path $plugins 'version-1-11-240-0.bin'))) {
    $archive = Get-ChildItem $downloads -File -Filter '*.zip' -ErrorAction SilentlyContinue | Where-Object Name -match 'address.*library' | Sort-Object LastWriteTime -Descending | Select-Object -First 1
    if (-not $archive) { throw 'The Address Library is missing. Download its 1.11.240 file from nexusmods.com/fallout4/mods/47327, put it in the downloads folder as it is, and run this again.' }
    $work = Join-Path $env:TEMP "coop-address-$PID"
    Expand-Archive $archive.FullName $work -Force
    $bin = Get-ChildItem $work -Recurse -Filter 'version-1-11-240-0.bin' | Select-Object -First 1
    if (-not $bin) { throw "$($archive.Name) is not for Fallout 4 1.11.240. Download that version's file and run this again." }
    Put $bin.FullName 'Data\F4SE\Plugins\version-1-11-240-0.bin'
    Remove-Item -Recurse -Force $work
}

$files = Join-Path $here 'files'
Get-ChildItem $files -Recurse -File | ForEach-Object { Put $_.FullName $_.FullName.Substring($files.Length + 1) }
$installed | Set-Content $list -Encoding UTF8

# Loose files (the menu and the health bars) are read only with this on.
$custom = Join-Path (Split-Path $data -Parent) 'Fallout4Custom.ini'
Set-Ini $custom 'Archive' @{ 'bInvalidateOlderFiles' = 1; 'sResourceDataDirsFinal' = '' }
''
'Co-op is installed. Both PCs need this same version.'
