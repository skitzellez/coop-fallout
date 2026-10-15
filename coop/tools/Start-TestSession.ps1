# Copyright (c) 2026 Skitzelles - part of COOP Fallout (fork of F4Multiplayer). GPL-3.0-or-later; see LICENSE.
# Automated-test start: both games in test mode, each loading the newest save in its test folder
# (copies of the players' co-op saves: Saves\Coop_Test_P1 / P2). The players' real saves are not used.
param([switch]$FreshCopy, [switch]$Background)   # -Background: move the windows off screen once started
$t = $PSScriptRoot
$saves = Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'My Games\Fallout4\Saves'
function Dev([int]$p, [string[]]$c) { & "$t\devctl.ps1" $p @c 2>&1 | Where-Object { "$_" -notmatch '^\[p\d\] >' } }
if ($FreshCopy) {
    foreach ($n in 1, 2) {
        $dst = Join-Path $saves "Coop_Test_P$n"
        if (Test-Path $dst) { [IO.Directory]::Delete($dst, $true) }
        Copy-Item (Join-Path $saves "Coop_P$n") $dst -Recurse
    }
}
& "$t\Start-Coop.ps1" -Restore | Out-Null
& "$t\Start-Coop.ps1" -Test | Select-Object -Last 2
if ($Background) { & "$t\Hide-Games.ps1" }
Start-Sleep -Seconds 4
# Leave the title screen with the controller first: console commands sent to a game still on
# "Press any button" have hung it.
foreach ($p in 1, 2) { Dev $p 'pad 0 0 0 0 0 0 1000 150' | Out-Null }
Start-Sleep -Seconds 7
foreach ($p in 1, 2) {
    $newest = Get-ChildItem (Join-Path $saves "Coop_Test_P$p") -Filter *.fos | Sort-Object LastWriteTime | Select-Object -Last 1
    Dev $p ('console load "{0}"' -f $newest.BaseName) | Out-Null
}
foreach ($i in 1..90) { Start-Sleep -Seconds 1; if ((Dev 1 'status') -match 'ingame=true' -and (Dev 2 'status') -match 'ingame=true') { break } }
Start-Sleep -Seconds 10
foreach ($p in 1, 2) { "P$p " + (Dev $p 'status') }
