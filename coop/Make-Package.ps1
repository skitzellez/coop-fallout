# Builds the folder both PCs install from: Make-Package.ps1 -Out <folder> -Version <2.2.0> [-Downloads <folder with F4SE and the Address Library>]
param([Parameter(Mandatory)][string]$Out, [Parameter(Mandatory)][ValidatePattern('^\d+\.\d+\.\d+$')][string]$Version, [string]$Downloads = '')
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
if (Test-Path $Out) { throw "$Out is already there. Choose a new folder." }
$plugins = Join-Path $Out 'files\Data\F4SE\Plugins'
$movies = Join-Path $Out 'files\Data\Interface\F4Multiplayer'
New-Item -ItemType Directory -Force "$plugins\F4Multiplayer\lang", "$plugins\F4Multiplayer\CoopRules", $movies, "$Out\tools", "$Out\downloads" | Out-Null
Copy-Item "$root\build\windows\x64\releasedbg\F4Multiplayer.dll" $plugins
Copy-Item "$root\dist\lang\*.txt" "$plugins\F4Multiplayer\lang"
Copy-Item "$root\dist\CoopRules\*.txt" "$plugins\F4Multiplayer\CoopRules" -ErrorAction SilentlyContinue
Copy-Item "$root\dist\about.txt" "$plugins\F4Multiplayer"
Copy-Item "$root\dist\RELEASE-0.40.2.md" "$plugins\F4Multiplayer\release-notes.md"
Copy-Item "$root\dist\data\*" (Join-Path $Out 'files\Data') -Recurse -Force  # the snow's flakes
foreach ($m in 'MPMenu', 'PingHud', 'TalkHud', 'HealthHud') { Copy-Item "$root\dist\movies\$m.swf" $movies }
foreach ($s in 'Common.ps1', 'Install.ps1', 'Play.ps1', 'Update.ps1', 'SplitScreen.ps1') { Copy-Item "$PSScriptRoot\$s" "$Out\tools" }
Copy-Item "$PSScriptRoot\README.txt" $Out
[IO.File]::WriteAllText("$((Resolve-Path $Out).Path)\tools\version.txt", $Version)
Copy-Item "$root\LICENSE" "$Out\LICENSE.txt"
Copy-Item "$root\EXCEPTIONS" "$Out\LICENSE-EXCEPTIONS.txt"
if ($Downloads) { Copy-Item "$Downloads\f4se_0_07_09*.7z", "$Downloads\AddressLibrary*.zip" "$Out\downloads" }
else { "Put these two files here as they are, then run '1 - Install':`r`n`r`nF4SE 0.7.9: https://www.nexusmods.com/fallout4/mods/42147?tab=files`r`nAddress Library, the file for 1.11.240: https://www.nexusmods.com/fallout4/mods/47327?tab=files`r`n" | Set-Content "$Out\downloads\READ ME - two files go here.txt" -Encoding UTF8 }
$run = '@echo off{0}powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\{1}" {2}{0}{3}'
$nl = "`r`n"
@(
    @('1 - Install.cmd', 'Install.ps1', '', 'pause'), @('2 - Play Co-op.cmd', 'Play.ps1', '', 'if errorlevel 1 pause'),
    @('3 - Split Screen.cmd', 'SplitScreen.ps1', '', 'if errorlevel 1 pause'), @('Uninstall.cmd', 'Install.ps1', '-Uninstall', 'pause')
) | ForEach-Object { [IO.File]::WriteAllText((Join-Path $Out $_[0]), ($run -f $nl, $_[1], $_[2], $_[3]) + $nl) }
"Package: $Out"
