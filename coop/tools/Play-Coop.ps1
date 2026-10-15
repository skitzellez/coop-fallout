# Copyright (c) 2026 Skitzelles - part of COOP Fallout (fork of F4Multiplayer). GPL-3.0-or-later; see LICENSE.
# One step: start both copies of Fallout 4 in split-screen, joined to each other.
#   top    = Player 1, Xbox controller (keyboard and mouse also work there)
#   bottom = Player 2, PlayStation controller
# Each player picks NEW (first time) or CONTINUE in their own half. When both games are closed, your normal
# Fallout 4 settings are put back.
$t = $PSScriptRoot
$host.UI.RawUI.WindowTitle = 'COOP Fallout - leave this window open while you play'
# Steam must be running AND signed in: started too early (right after the PC starts) both games close at once.
function Test-SteamReady {
    $active = Get-ItemProperty 'HKCU:\Software\Valve\Steam\ActiveProcess' -ErrorAction SilentlyContinue
    [bool]((Get-Process steam -ErrorAction SilentlyContinue) -and $active -and $active.ActiveUser)
}
if (-not (Test-SteamReady)) {
    'Waiting for Steam...'
    if (-not (Get-Process steam -ErrorAction SilentlyContinue)) { Start-Process 'steam://open/main' }
    foreach ($i in 1..60) { Start-Sleep -Seconds 2; if (Test-SteamReady) { break } }
    Start-Sleep -Seconds 10
}
& "$t\Start-Coop.ps1" -Restore | Out-Null      # in case the last session ended badly
'Starting both games...'
& "$t\Start-Coop.ps1" | Select-Object -Last 3
''
'Top half    = Player 1 (Xbox controller)'
'Bottom half = Player 2 (PlayStation controller)'
'Close both games when you are done; this window then restores your normal settings.'
Get-Process Fallout4 -ErrorAction SilentlyContinue | ForEach-Object { $_.WaitForExit() }
& "$t\Start-Coop.ps1" -Restore
Start-Sleep -Seconds 3
