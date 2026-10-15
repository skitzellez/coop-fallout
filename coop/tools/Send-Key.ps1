# Copyright (c) 2026 Skitzelles - part of COOP Fallout (fork of F4Multiplayer). GPL-3.0-or-later; see LICENSE.
# Test helper: gives Player 1's window the keyboard and holds one key (hardware scan code) for a while.
#   .\Send-Key.ps1 -Scan 0x11 -Ms 2000     # W
param([int]$Scan = 0x11, [int]$Ms = 1500, [int]$Player = 1)
Add-Type @'
using System; using System.Runtime.InteropServices;
public class CoopKey {
  [StructLayout(LayoutKind.Sequential)] public struct KI { public ushort vk, scan; public uint flags, time; public IntPtr extra; public uint pad1, pad2; }
  [StructLayout(LayoutKind.Sequential)] public struct INPUT { public uint type; public KI ki; }
  [DllImport("user32.dll")] public static extern uint SendInput(uint n, INPUT[] inputs, int size);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
  public static void Key(ushort scan, bool up) { var i = new INPUT[1]; i[0].type = 1; i[0].ki.scan = scan; i[0].ki.flags = 8u | (up ? 2u : 0u); SendInput(1, i, Marshal.SizeOf(typeof(INPUT))); }
}
'@
$ids = Get-Content (Join-Path $PSScriptRoot '..\backups\launcher-pids.txt')
$p = Get-Process -Id ([int]$ids[$Player - 1])
# Windows only lets a background script change the front window right after some input: tap Alt first.
[CoopKey]::Key(0x38, $false); [CoopKey]::Key(0x38, $true)
[void][CoopKey]::SetForegroundWindow($p.MainWindowHandle); Start-Sleep -Milliseconds 400
if ([CoopKey]::GetForegroundWindow() -ne $p.MainWindowHandle) { "player $Player window is not in front - no key sent"; return }
[CoopKey]::Key($Scan, $false); Start-Sleep -Milliseconds $Ms; [CoopKey]::Key($Scan, $true)
"held scan code 0x$('{0:X2}' -f $Scan) for $Ms ms on player $Player (pid $($p.Id))"
