# Copyright (c) 2026 Skitzelles - part of COOP Fallout (fork of F4Multiplayer). GPL-3.0-or-later; see LICENSE.
# Test helper: Player 2 side-steps right and left in front of Player 1 for each "pupdbg" setting; saves a sheet of
# Player 1's view (the stand-in's pose) so the correct direction mapping can be picked by eye.
param([string[]]$Settings = @('unsigned 1'), [string]$Name = 'strafe', [double]$Stick = 0.9, [int]$Distance = 380)
$t = $PSScriptRoot
$ev = Join-Path $t '..\evidence'
Add-Type -AssemblyName System.Drawing
function Dev([int]$p, [string[]]$c) { & "$t\devctl.ps1" $p @c 2>&1 | Where-Object { "$_" -notmatch '^\[p\d\] >' } }
function Pos($p) { ((Dev $p 'pos') -replace '^ref=\S+ x=(\S+) y=(\S+) z=(\S+) rz=(\S+).*', '$1 $2 $3 $4') -split ' ' }
function Grab {
    $b = New-Object System.Drawing.Bitmap 1400, 440
    $g = [System.Drawing.Graphics]::FromImage($b); $g.CopyFromScreen(260, 60, 0, 0, $b.Size); $g.Dispose(); $b
}
$w = Pos 1
Dev 1 @('console player.setangle z 0', 'console player.setangle x 0') | Out-Null
$cells = @()
foreach ($setting in $Settings) {
    Dev 1 "pupdbg $setting" | Out-Null
    foreach ($dir in 1, -1) {
        # back to the start: in front of the watcher, facing them
        Dev 2 @(("setpos 14 {0:F0} {1:F0} {2}" -f ([double]$w[0] - $dir * 110), ([double]$w[1] + $Distance), $w[2]), 'console player.setangle z 180') | Out-Null
        Start-Sleep -Milliseconds 1500
        Dev 2 ("pad {0} 0 0 0 0 0 0 1500" -f ($Stick * $dir)) | Out-Null
        Start-Sleep -Milliseconds 550
        $a = Grab; Start-Sleep -Milliseconds 300; $b = Grab
        $side = if ($dir -gt 0) { 'her right' } else { 'her left' }
        $cells += , @("$setting | P2 side-steps to $side", $a, $b)
        Start-Sleep -Milliseconds 900
    }
}
$sheet = New-Object System.Drawing.Bitmap 2800, (460 * $cells.Count)
$g = [System.Drawing.Graphics]::FromImage($sheet)
$font = New-Object System.Drawing.Font 'Segoe UI', 13
for ($i = 0; $i -lt $cells.Count; $i++) {
    $g.DrawImage($cells[$i][1], 0, $i * 460 + 20); $g.DrawImage($cells[$i][2], 1400, $i * 460 + 20)
    $g.FillRectangle([System.Drawing.Brushes]::Black, 0, $i * 460, 2800, 22)
    $g.DrawString($cells[$i][0], $font, [System.Drawing.Brushes]::Yellow, 4, $i * 460 - 2)
}
$g.Dispose(); $sheet.Save((Join-Path $ev "$Name.png")); $sheet.Dispose()
Dev 1 'pupdbg'
"saved $Name.png"
