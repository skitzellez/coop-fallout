# Copyright (c) 2026 Skitzelles - part of COOP Fallout (fork of F4Multiplayer). GPL-3.0-or-later; see LICENSE.
# Automated check: start both copies, put both players outside Vault 111, report what each one sees.
param([string]$Tag = 'session', [switch]$KeepRunning)
$t = $PSScriptRoot
$ev = Join-Path $t '..\evidence'
function Dev([int]$Player, [string[]]$Cmds) { & "$t\devctl.ps1" $Player @Cmds 2>&1 | Where-Object { "$_" -notmatch '^\[p\d\] >' } }
function Shot([string]$Name) {
    Add-Type -AssemblyName System.Drawing
    $b = New-Object System.Drawing.Bitmap 1920, 1080; $g = [System.Drawing.Graphics]::FromImage($b)
    $g.CopyFromScreen(0, 0, 0, 0, $b.Size); $b.Save((Join-Path $ev "${Tag}_$Name.png")); $g.Dispose(); $b.Dispose()
}
function Short([string]$s) { ($s -replace ' world:.*?npcs:', ' … npcs:' -replace ' quests:.*?players:', ' … players:') }

if (-not (Get-Process Fallout4 -ErrorAction SilentlyContinue)) {
    & "$t\Start-Coop.ps1" | Select-Object -Last 3
    foreach ($p in 1, 2) { foreach ($i in 1..60) { try { if ((Dev $p 'ping') -match 'pong') { break } } catch { Start-Sleep -Seconds 1 } } }
    Start-Sleep -Seconds 15
    Dev 1 'console coc Vault111Ext' | Out-Null
    Dev 2 'console coc Vault111Ext' | Out-Null
    foreach ($i in 1..60) { Start-Sleep -Seconds 1; if ((Dev 1 'status') -match 'ingame=true' -and (Dev 2 'status') -match 'ingame=true') { break } }
    Start-Sleep -Seconds 6
    # stand a few steps apart, facing each other, and stay alive during tests
    Dev 1 @('console tgm', 'setpos 14 -89377 91656 8876') | Out-Null
    Dev 2 @('console tgm', 'setpos 14 -89150 91500 8876') | Out-Null
    Start-Sleep -Seconds 6
}
foreach ($p in 1, 2) { "--- player $p"; Dev $p @('status', 'pos'); Short (Dev $p 'net status'); Dev $p 'pad' }
Shot 'both'
if (-not $KeepRunning) { Get-Process Fallout4 | ForEach-Object { Stop-Process -Id $_.Id -Confirm:$false }; Start-Sleep 3; & "$t\Start-Coop.ps1" -Restore }
