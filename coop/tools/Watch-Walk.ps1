# Copyright (c) 2026 Skitzelles - part of COOP Fallout (fork of F4Multiplayer). GPL-3.0-or-later; see LICENSE.
# Test helper: one player moves through a list of phases while the other watches; saves a sheet with two
# full-resolution crops of the watcher's view per phase so the mover's stand-in animation can be judged.
#   .\Watch-Walk.ps1 -Mover 2 -Watcher 1 -Name walk_p2
param([int]$Mover = 2, [int]$Watcher = 1, [string]$Name = 'walk', [string[]]$Phases)
$t = $PSScriptRoot
$ev = Join-Path $t '..\evidence'
Add-Type -AssemblyName System.Drawing
function Dev([int]$p, [string[]]$c) { & "$t\devctl.ps1" $p @c 2>&1 | Where-Object { "$_" -notmatch '^\[p\d\] >' } }
function Pos($p) { ((Dev $p 'pos') -replace '^ref=\S+ x=(\S+) y=(\S+) z=(\S+) rz=(\S+).*', '$1 $2 $3 $4') -split ' ' }
if (-not $Phases) {
    $Phases = @(
        'run, as loaded|0.9 0 0 0 0 0 0',
        'slow walk|0.4 0 0 0 0 0 0',
        'toggle weapon (X)|BUTTON 4000 250',
        'run|0.9 0 0 0 0 0 0',
        'slow walk|0.4 0 0 0 0 0 0',
        'sneak (L3)|BUTTON 0040 200',
        'sneak walk|0.9 0 0 0 0 0 0',
        'stand up (L3)|BUTTON 0040 200',
        'jump (Y) then run|BUTTON 8000 200',
        'run after jump|0.9 0 0 0 0 0 0'
    )
}
# watcher looks north, mover stands 420 units in front of them facing back
$w = Pos $Watcher
Dev $Watcher @('console player.setangle z 0', 'console player.setangle x 0') | Out-Null
Dev $Mover @(("setpos 14 {0:F0} {1:F0} {2}" -f [double]$w[0], ([double]$w[1] + 420), $w[2]), 'console player.setangle z 180') | Out-Null
Start-Sleep -Seconds 3
$y0 = if ($Watcher -eq 1) { 110 } else { 650 }
$rows = @()
$dir = 1
foreach ($phase in $Phases) {
    $label, $cmd = $phase -split '\|'
    if ($cmd -like 'BUTTON*') {
        $null, $btn, $ms = $cmd -split ' '
        Dev $Mover "pad 0 0 0 0 0 0 $btn $ms" | Out-Null
        Start-Sleep -Milliseconds 1800
        continue
    }
    $parts = $cmd -split ' '
    $parts[0] = [string]([double]$parts[0] * $dir); $dir = -$dir
    Dev $Mover ("pad " + ($parts -join ' ') + " 2400") | Out-Null
    $shots = @()
    foreach ($k in 1..2) {
        Start-Sleep -Milliseconds 800
        $b = New-Object System.Drawing.Bitmap 1100, 300
        $g = [System.Drawing.Graphics]::FromImage($b); $g.CopyFromScreen(410, $y0, 0, 0, $b.Size); $g.Dispose()
        $shots += $b
    }
    $rows += , @($label, $shots)
    Start-Sleep -Milliseconds 1400
}
$sheet = New-Object System.Drawing.Bitmap 2200, (320 * $rows.Count)
$g = [System.Drawing.Graphics]::FromImage($sheet)
$font = New-Object System.Drawing.Font 'Segoe UI', 14
for ($i = 0; $i -lt $rows.Count; $i++) {
    $g.DrawImage($rows[$i][1][0], 0, $i * 320 + 20); $g.DrawImage($rows[$i][1][1], 1100, $i * 320 + 20)
    $g.FillRectangle([System.Drawing.Brushes]::Black, 0, $i * 320, 2200, 22)
    $g.DrawString("mover P$Mover : $($rows[$i][0])", $font, [System.Drawing.Brushes]::Yellow, 4, $i * 320 - 3)
}
$g.Dispose(); $sheet.Save((Join-Path $ev "$Name.png")); $sheet.Dispose()
"saved $Name.png ($($rows.Count) phases)"
