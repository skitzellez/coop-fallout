# Copyright (c) 2026 Skitzelles - part of COOP Fallout (fork of F4Multiplayer). GPL-3.0-or-later; see LICENSE.
# Lists named kernel objects (like Sysinternals WinObj) so two snapshots can be diffed.
param([string]$Type = 'Mutant')
Add-Type @'
using System; using System.Collections.Generic; using System.Runtime.InteropServices;
public static class ObjDir {
  [StructLayout(LayoutKind.Sequential)] struct US { public ushort Length, MaximumLength; public IntPtr Buffer; }
  [StructLayout(LayoutKind.Sequential)] struct OA { public int Length; public IntPtr RootDirectory; public IntPtr ObjectName; public uint Attributes; public IntPtr SD, SQOS; }
  [DllImport("ntdll.dll")] static extern int NtOpenDirectoryObject(out IntPtr h, uint access, ref OA oa);
  [DllImport("ntdll.dll")] static extern int NtQueryDirectoryObject(IntPtr h, IntPtr buf, int len, bool single, bool restart, ref uint ctx, out uint retlen);
  [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
  public static List<string> List(string path) {
    var res = new List<string>(); var name = new US(); name.Buffer = Marshal.StringToHGlobalUni(path); name.Length = (ushort)(path.Length*2); name.MaximumLength = (ushort)(path.Length*2+2);
    IntPtr pn = Marshal.AllocHGlobal(Marshal.SizeOf(typeof(US))); Marshal.StructureToPtr(name, pn, false);
    var oa = new OA(); oa.Length = Marshal.SizeOf(typeof(OA)); oa.ObjectName = pn; oa.Attributes = 0x40;
    IntPtr h; if (NtOpenDirectoryObject(out h, 1, ref oa) != 0) return res;
    IntPtr buf = Marshal.AllocHGlobal(1<<16); uint ctx = 0, ret; bool restart = true;
    while (NtQueryDirectoryObject(h, buf, 1<<16, true, restart, ref ctx, out ret) == 0) { restart = false;
      var n = (US)Marshal.PtrToStructure(buf, typeof(US)); var t = (US)Marshal.PtrToStructure(IntPtr.Add(buf, Marshal.SizeOf(typeof(US))), typeof(US));
      res.Add(Marshal.PtrToStringUni(t.Buffer, t.Length/2) + " " + Marshal.PtrToStringUni(n.Buffer, n.Length/2)); }
    CloseHandle(h); return res; }
}
'@
$sid = (Get-Process -Id $PID).SessionId
([ObjDir]::List("\Sessions\$sid\BaseNamedObjects") | ForEach-Object { "S:$_" }) + ([ObjDir]::List('\BaseNamedObjects') | ForEach-Object { "G:$_" }) | Where-Object { $_ -match "^[SG]:$Type " } | Sort-Object
