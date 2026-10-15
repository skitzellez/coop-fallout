# Copyright (c) 2026 Skitzelles - part of COOP Fallout (fork of F4Multiplayer). GPL-3.0-or-later; see LICENSE.
# Returns the Fallout 4 install folder on this PC (looks through every Steam library).
$steam = (Get-ItemProperty 'HKLM:\SOFTWARE\WOW6432Node\Valve\Steam' -ErrorAction SilentlyContinue).InstallPath
if (-not $steam) { $steam = (Get-ItemProperty 'HKCU:\Software\Valve\Steam' -ErrorAction SilentlyContinue).SteamPath }
if (-not $steam) { throw 'Steam was not found on this PC.' }
$libraries = @($steam)
$vdf = Join-Path $steam 'steamapps\libraryfolders.vdf'
if (Test-Path $vdf) {
    $libraries += Get-Content $vdf | Select-String '"path"' | ForEach-Object { ($_.Line -split '"')[3] -replace '\\\\', '\' }
}
foreach ($library in ($libraries | Select-Object -Unique)) {
    $game = Join-Path $library 'steamapps\common\Fallout 4'
    if (Test-Path (Join-Path $game 'Fallout4.exe')) { return $game }
}
throw 'Fallout 4 was not found in any Steam library on this PC.'
