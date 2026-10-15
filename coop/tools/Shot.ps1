# Copyright (c) 2026 Skitzelles - part of COOP Fallout (fork of F4Multiplayer). GPL-3.0-or-later; see LICENSE.
# Test helper: saves the whole screen (both views) to evidence\<Name>.png plus a 1280x720 copy <Name>_s.png.
param([string]$Name = 'shot')
Add-Type -AssemblyName System.Drawing
$ev = Join-Path $PSScriptRoot '..\evidence'
$b = New-Object System.Drawing.Bitmap 1920, 1080; $g = [System.Drawing.Graphics]::FromImage($b)
$g.CopyFromScreen(0, 0, 0, 0, $b.Size)
$s = New-Object System.Drawing.Bitmap 1280, 720; $g2 = [System.Drawing.Graphics]::FromImage($s); $g2.DrawImage($b, 0, 0, 1280, 720)
$b.Save((Join-Path $ev "$Name.png")); $s.Save((Join-Path $ev "${Name}_s.png"))
$g.Dispose(); $g2.Dispose(); $b.Dispose(); $s.Dispose()
