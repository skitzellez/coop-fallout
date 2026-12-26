# COOP Fallout: two players on one PC. Starts two copies of Fallout 4, one above the other, that play together over this
# PC alone (127.0.0.1; nothing leaves the PC, no firewall question). Your own display settings are put back when both close.
#   Player 1 (top): Xbox controller, or keyboard and mouse.   Player 2 (bottom): PlayStation controller, or a second one.
param(
    [switch]$Restore,                      # only put the display settings back
    [switch]$Test,                         # automated tests: saves go to Saves\Coop_Test_P<n>
    [switch]$SideBySide,                   # left and right instead of top and bottom
    [string]$Pad1 = 'xbox', [string]$Pad2 = 'playstation',
    [int]$Width = 0, [int]$Height = 0
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'Common.ps1')
$game = Find-Fallout4
$docs = Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'My Games\Fallout4'
$f4se = Join-Path $docs 'F4SE'
$prefs = Join-Path $docs 'Fallout4Prefs.ini'
$custom = Join-Path $docs 'Fallout4Custom.ini'
$state = Join-Path $docs 'F4SE\coop-display-backup'

function Restore-Display {
    if (-not (Test-Path $state)) { return }
    foreach ($f in 'Fallout4Prefs.ini', 'Fallout4Custom.ini') { if (Test-Path "$state\$f") { Copy-Item "$state\$f" $docs -Force } }
    if ((Test-Path "$state\no-custom.flag") -and (Test-Path $custom)) { [IO.File]::Delete($custom) }
    [IO.Directory]::Delete($state, $true)
    'Your own display settings are back.'
}
if ($Restore) { Restore-Display; return }
if (Get-Process Fallout4 -ErrorAction SilentlyContinue | Where-Object { -not $_.HasExited }) { throw 'Fallout 4 is already running. Close it first.' }
Wait-Steam

Add-Type @'
using System; using System.Runtime.InteropServices;
public class CoopWin {
  [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h, IntPtr after, int x, int y, int w, int hh, uint flags);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern int GetSystemMetrics(int i);
  [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
}
'@
[void][CoopWin]::SetProcessDPIAware()
$screenW = if ($Width) { $Width } else { [CoopWin]::GetSystemMetrics(0) }
$screenH = if ($Height) { $Height } else { [CoopWin]::GetSystemMetrics(1) }
if ($SideBySide) { $w = [int]($screenW / 2); $h = $screenH } else { $w = $screenW; $h = [int]($screenH / 2) }

if (-not (Test-Path $state)) {
    New-Item -ItemType Directory -Force $state | Out-Null
    Copy-Item $prefs $state
    if (Test-Path $custom) { Copy-Item $custom $state } else { New-Item "$state\no-custom.flag" -ItemType File | Out-Null }
}
Set-Ini $prefs 'Display' @{ 'bFull Screen' = 0; 'bBorderless' = 1; 'iSize W' = $w; 'iSize H' = $h; 'iLocation X' = 0; 'iLocation Y' = 0 }
Set-Ini $custom 'General' @{ 'bAlwaysActive' = 1; 'sIntroSequence' = ''; 'fChancesToPlayAlternateIntro' = 0; 'uMainMenuDelayBeforeAllowSkip' = 0 }
Set-Ini $custom 'Display' @{ 'iLocation X' = 0; 'iLocation Y' = 0 }
Set-Ini $custom 'Archive' @{ 'bInvalidateOlderFiles' = 1; 'sResourceDataDirsFinal' = '' }
if (-not (Test-Path (Join-Path $game 'steam_appid.txt'))) { [IO.File]::WriteAllText((Join-Path $game 'steam_appid.txt'), '377160') }

# Each copy's own settings file. The mod adds every other setting at its default the first time.
$plugins = Join-Path $game 'Data\F4SE\Plugins'
$dev = if ($Test) { 'true' } else { 'false' }
Set-Key (Join-Path $plugins 'F4Multiplayer.p1.ini') ([ordered]@{ bHost = 'true'; sTransport = 'enet'; sServerAddress = ''; iPort = '7779'; sPlayerName = 'character'; bVoiceChat = 'false'; bDevChannel = $dev; iDevChannelPort = '7821' })
Set-Key (Join-Path $plugins 'F4Multiplayer.p2.ini') ([ordered]@{ bHost = 'false'; sTransport = 'enet'; sServerAddress = '127.0.0.1:7779'; iPort = '7779'; sPlayerName = 'character'; bVoiceChat = 'false'; bDevChannel = $dev; iDevChannelPort = '7822' })

Get-ChildItem $f4se -Filter 'F4Multiplayer_p*.pid' -ErrorAction SilentlyContinue | ForEach-Object { [IO.File]::Delete($_.FullName) }
$pads = @('', $Pad1, $Pad2)
foreach ($n in 1, 2) {
    $env:F4MP_PLAYER = "$n"; $env:F4MP_PAD = $pads[$n]; $env:F4MP_TEST = if ($Test) { '1' } else { $null }
    Start-Process -FilePath (Join-Path $game 'f4se_loader.exe') -WorkingDirectory $game | Out-Null
    Start-Sleep -Milliseconds 400
}
$env:F4MP_PLAYER = $null; $env:F4MP_PAD = $null; $env:F4MP_TEST = $null

$ids = @(0, 0, 0)
foreach ($n in 1, 2) {
    $file = Join-Path $f4se "F4Multiplayer_p$n.pid"
    foreach ($i in 1..120) { if (Test-Path $file) { break }; Start-Sleep -Milliseconds 500 }
    if (-not (Test-Path $file)) { throw "Player $n's game did not start. Run '1 - Install' again, then try once more." }
    $ids[$n] = [int](Get-Content $file -Raw)
}
foreach ($n in 1, 2) {
    $process = Get-Process -Id $ids[$n]
    foreach ($i in 1..120) { $process.Refresh(); if ($process.MainWindowHandle -ne 0) { break }; Start-Sleep -Milliseconds 500 }
    $x = if ($SideBySide) { ($n - 1) * $w } else { 0 }; $y = if ($SideBySide) { 0 } else { ($n - 1) * $h }
    # On top: a copy that another window covers completely stops drawing.
    $after = if ($Test) { [IntPtr]::Zero } else { [IntPtr](-1) }
    [void][CoopWin]::SetWindowPos($process.MainWindowHandle, $after, $x, $y, $w, $h, 0x0040)
    "Player ${n}: ready (process $($ids[$n]))"
}
if ($Test) { return }
[void][CoopWin]::SetForegroundWindow((Get-Process -Id $ids[1]).MainWindowHandle)
''
'Player 1 loads or starts a game first. Player 2 then loads theirs and joins by itself.'
'Leave this window open: it puts your display settings back when both games are closed.'
foreach ($n in 1, 2) { try { (Get-Process -Id $ids[$n]).WaitForExit() } catch { } }
Restore-Display
