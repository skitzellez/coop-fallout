# Copyright (c) 2026 Skitzelles - part of COOP Fallout (fork of F4Multiplayer). GPL-3.0-or-later; see LICENSE.
# Moves every Fallout 4 window off the visible screen (and back with -Back) so automated tests can run
# while the PC is used for something else. The games keep running: an off-screen window is not "covered".
param([switch]$Back)
Add-Type -Namespace Coop -Name Bg -MemberDefinition '[DllImport("user32.dll")] public static extern bool SetWindowPos(System.IntPtr h, System.IntPtr after, int x, int y, int w, int hh, uint flags);' -ErrorAction SilentlyContinue
$n = 0
Get-Process Fallout4 -ErrorAction SilentlyContinue | Where-Object { $_.MainWindowHandle -ne 0 } | Sort-Object StartTime | ForEach-Object {
    $y = if ($Back) { $n * 540 } else { 3000 + $n * 600 }
    # 0x0011 = keep size, do not activate; -2 = not always-on-top
    [void][Coop.Bg]::SetWindowPos($_.MainWindowHandle, [IntPtr]$(if ($Back) { -1 } else { -2 }), 0, $y, 0, 0, 0x0011)
    $n++
}
"$n game window(s) moved $(if ($Back) { 'back on screen' } else { 'off screen' })"
