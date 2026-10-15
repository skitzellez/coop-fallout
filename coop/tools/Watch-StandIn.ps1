# Copyright (c) 2026 Skitzelles - part of COOP Fallout (fork of F4Multiplayer). GPL-3.0-or-later; see LICENSE.
# Captures a close-up strip of Player 2's stand-in on Player 1's screen while Player 2 moves,
# to judge by eye whether it walks or glides.
#   Watch-StandIn.ps1 -Name strip_x [-Lx 0] [-Ly 30000] [-Drawn] [-Sneak]
param([Parameter(Mandatory)][string]$Name, [int]$Lx = 0, [int]$Ly = 30000, [switch]$Drawn, [int]$Frames = 4, [int]$StartDx = 450, [int]$StartDy = -700)
. "$PSScriptRoot\TestLib.ps1"
Add-Type -AssemblyName System.Drawing
$evidence = Join-Path (Split-Path $PSScriptRoot -Parent) 'evidence'
$stand = Field (Net 1) 'puppet=(\S+)'
MoveTo 2 (PlayerPos 1) $StartDx $StartDy 10
Start-Sleep 2
DevAll 2 @('console player.setangle z 0', 'console player.setangle x 0')
Dev 2 "draw $(if ($Drawn) { 'on' } else { 'off' })" | Out-Null
Start-Sleep 3
$before = (Dev 1 'puppets') -split '\] \[' | Where-Object { $_ -match $stand } | Select-Object -First 1
Dev 2 "pad $Lx $Ly 0 0 0 0 0 4500" | Out-Null
Start-Sleep -Milliseconds 800
$files = @()
foreach ($k in 1..$Frames) { Face 1 (RefPos 1 $stand) 80; Shot "_strip$k"; $files += (Join-Path $evidence "_strip$k.png") }
$after = (Dev 1 'puppets') -split '\] \[' | Where-Object { $_ -match $stand } | Select-Object -First 1
$out = New-Object System.Drawing.Bitmap (300 * $Frames), 300
$g = [System.Drawing.Graphics]::FromImage($out)
$i = 0
foreach ($f in $files) {
    if (Test-Path $f) {
        $b = [System.Drawing.Bitmap]::FromFile($f)
        $w = [int]($b.Width * 0.14); $h = [int]($b.Height * 0.36)
        $src = New-Object System.Drawing.Rectangle ([int]($b.Width / 2 - $w / 2)), ([int]($b.Height * 0.25 - $h / 2)), $w, $h
        $g.DrawImage($b, (New-Object System.Drawing.Rectangle ($i * 300), 0, 300, 300), $src, [System.Drawing.GraphicsUnit]::Pixel)
        $b.Dispose()
    }
    $i++
}
$out.Save((Join-Path $evidence "$Name.png")); $g.Dispose(); $out.Dispose()
foreach ($f in $files) { foreach ($x in $f, ($f -replace '\.png$', '_s.png')) { if (Test-Path $x) { [IO.File]::Delete($x) } } }
"stand-in $stand before: $(Field $before '(moving=.*)')"
"stand-in $stand during: $(Field $after '(moving=.*)')"
"strip: $(Join-Path $evidence "$Name.png")"
