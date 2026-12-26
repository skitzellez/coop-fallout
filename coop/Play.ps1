# COOP Fallout: starts Fallout 4 with co-op. Co-op characters are kept in their own save folder, apart from your other saves.
#   -NormalSaves: play co-op with your ordinary saves instead.
#   -NoUpdate: start without looking for a new version.
param([switch]$NormalSaves, [switch]$NoUpdate)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'Common.ps1')
$game = Find-Fallout4
$docs = Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'My Games\Fallout4'
if (Get-Process Fallout4 -ErrorAction SilentlyContinue | Where-Object { -not $_.HasExited }) { throw 'Fallout 4 is already running.' }
# A new version, when there is one, is installed first, and its own Play goes on.
if (-not $NoUpdate -and (& (Join-Path $PSScriptRoot 'Update.ps1') | Select-Object -Last 1) -eq $true) {
    & (Join-Path $PSScriptRoot 'Play.ps1') -NormalSaves:$NormalSaves -NoUpdate
    return
}
if (-not (Test-Path (Join-Path $game 'Data\F4SE\Plugins\F4Multiplayer.dll'))) { throw "Co-op is not installed on this PC yet. Run '1 - Install' first." }
if (Test-Path (Join-Path $docs 'F4SE\coop-display-backup')) { & (Join-Path $PSScriptRoot 'SplitScreen.ps1') -Restore }
Wait-Steam

# A window left off the screen by an earlier test is brought back.
$custom = Join-Path $docs 'Fallout4Custom.ini'
if ((Test-Path $custom) -and (Select-String -LiteralPath $custom -Pattern '^\s*iLocation [XY]\s*=\s*-\d{4,}' -Quiet)) {
    Set-Ini $custom 'Display' @{ 'iLocation X' = 0; 'iLocation Y' = 0 }
}
if (-not (Test-Path (Join-Path $game 'steam_appid.txt'))) { [IO.File]::WriteAllText((Join-Path $game 'steam_appid.txt'), '377160') }

if (-not $NormalSaves) {
    # Chosen once and remembered: the co-op folder this PC already plays in, else a new one.
    $remember = Join-Path $docs 'F4SE\coop-saves.txt'
    $folder = if (Test-Path $remember) { (Get-Content $remember -Raw).Trim() } else { '' }
    if ($folder -notmatch '^\w+$') {
        $newest = Get-ChildItem (Join-Path $docs 'Saves') -Directory -Filter 'Coop_P*' -ErrorAction SilentlyContinue |
            ForEach-Object { Get-ChildItem $_.FullName -Filter '*.fos' } | Sort-Object LastWriteTime | Select-Object -Last 1
        $folder = if ($newest) { $newest.Directory.Name } else { 'Coop' }
        New-Item -ItemType Directory -Force (Split-Path $remember) | Out-Null
        Set-Content $remember $folder
    }
    $env:F4MP_SAVES = $folder
    "Co-op saves: Documents\My Games\Fallout4\Saves\$folder"
}
Start-Process -FilePath (Join-Path $game 'f4se_loader.exe') -WorkingDirectory $game
$env:F4MP_SAVES = $null
'Starting Fallout 4. In the game: load or start a character, then press F1 to host or to join a friend.'
Start-Sleep -Seconds 6
