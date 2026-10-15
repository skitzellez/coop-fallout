# Copyright (c) 2026 Skitzelles - part of COOP Fallout (fork of F4Multiplayer). GPL-3.0-or-later; see LICENSE.
# Starts (again) one player's game of a running TEST session and loads its newest test save.
# Used by the recovery tests after one game crashed or was closed. The launcher's display
# settings must still be in place (the other game is running).
#   Start-OnePlayer.ps1 -Player 2 -Real    a real split-screen session (your own saves): starts the game and
#                                          places its window; you press a button and choose CONTINUE yourself.
param([Parameter(Mandatory)][ValidateSet(1, 2)][int]$Player, [string]$Save, [switch]$Real)
$t = $PSScriptRoot
$game = & "$t\Find-Fallout4.ps1"
$saves = Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'My Games\Fallout4\Saves'
function Dev([string]$c) { $o = & "$t\devctl.ps1" $Player $c 2>&1 | Select-Object -Last 1; if ($o) { $o.ToString() } else { '' } }
Add-Type -Namespace Coop -Name One -MemberDefinition '[DllImport("user32.dll")] public static extern bool SetWindowPos(System.IntPtr h, System.IntPtr after, int x, int y, int w, int hh, uint flags); [DllImport("user32.dll")] public static extern System.IntPtr SetParent(System.IntPtr child, System.IntPtr parent);' -ErrorAction SilentlyContinue
$before = @(Get-Process Fallout4 -ErrorAction SilentlyContinue | ForEach-Object Id)
# (The plugin answers the game's "already running?" check, so a single game can start beside the other.)
$env:F4MP_PLAYER = "$Player"; $env:F4MP_TEST = if ($Real) { $null } else { '1' }
Start-Process -FilePath (Join-Path $game 'f4se_loader.exe') -WorkingDirectory $game | Out-Null
$env:F4MP_PLAYER = $null; $env:F4MP_TEST = $null
$proc = $null
foreach ($i in 1..60) {
    Start-Sleep 1
    $proc = Get-Process Fallout4 -ErrorAction SilentlyContinue | Where-Object { $before -notcontains $_.Id -and $_.MainWindowHandle -ne 0 } | Select-Object -First 1
    if ($proc -and (Dev 'alive') -match '^\d+$') { break }
}
if (-not $proc) { throw "Player $Player's game did not start" }
Add-Type -AssemblyName System.Windows.Forms
$screen = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
$h = [int]($screen.Height / 2)
[void][Coop.One]::SetWindowPos($proc.MainWindowHandle, [IntPtr](-1), 0, ($Player - 1) * $h, $screen.Width, $h, 0x0040)
if ($Real) { "Player $Player's game is back (pid $($proc.Id)). Press a button in its half and choose CONTINUE; it rejoins by itself."; return }
Start-Sleep 6
Dev 'pad 0 0 0 0 0 0 1000 150' | Out-Null     # leave "Press any button" with the controller first
Start-Sleep 7
if (-not $Save) { $Save = (Get-ChildItem (Join-Path $saves "Coop_Test_P$Player") -Filter *.fos | Sort-Object LastWriteTime | Select-Object -Last 1).BaseName }
Dev ('console load "{0}"' -f $Save) | Out-Null
foreach ($i in 1..90) { Start-Sleep 1; if ((Dev 'status') -match 'ingame=true') { break } }
Start-Sleep 8
"P$Player pid $($proc.Id): $(Dev 'status')"
