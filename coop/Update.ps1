# COOP Fallout: gets the newest version from this project's own GitHub page, when there is one, and installs it.
# Called by Play.ps1 before the game starts. It never stops you from playing: with no internet, or when anything goes
# wrong, the version you have stays. To turn it off, make a file named "no updates.txt" beside "2 - Play Co-op".
# Answers $true when a new version was installed.
param([string]$Have = '')
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
$repo = 'skitzellez/coop-fallout'
$here = Split-Path $PSScriptRoot -Parent
$work = $null
try {
    if (Test-Path -LiteralPath (Join-Path $here 'no updates.txt')) { return $false }
    if (-not $Have) { $Have = (Get-Content (Join-Path $PSScriptRoot 'version.txt') -Raw).Trim() }
    [Net.ServicePointManager]::SecurityProtocol = [Net.ServicePointManager]::SecurityProtocol -bor [Net.SecurityProtocolType]::Tls12
    $agent = @{ 'User-Agent' = 'COOP-Fallout'; 'Accept' = 'application/vnd.github+json' }
    $releases = Invoke-RestMethod "https://api.github.com/repos/$repo/releases?per_page=20" -Headers $agent -TimeoutSec 8
    $best = $null
    foreach ($r in $releases) {
        if ($r.draft -or $r.tag_name -notmatch '^v(\d+\.\d+\.\d+)$') { continue }
        $v = [version]$Matches[1]
        $file = $r.assets | Where-Object { $_.name -eq "COOP-Fallout-$v.zip" } | Select-Object -First 1
        if ($file -and $v -gt [version]$Have -and (-not $best -or $v -gt $best.Version)) { $best = @{ Version = $v; File = $file } }
    }
    if (-not $best) { return $false }

    Write-Host "Co-op $($best.Version) is out (you have $Have). Updating..."
    if ($best.File.digest -notmatch '^sha256:([0-9a-f]{64})$') { throw 'GitHub gave no check sum for the download.' }
    $sum = $Matches[1]
    $url = [string]$best.File.browser_download_url
    if (-not $url.StartsWith("https://github.com/$repo/releases/download/")) { throw 'The download is not on the project''s own page.' }
    $work = Join-Path $env:TEMP "coop-update-$PID"
    New-Item -ItemType Directory -Force $work | Out-Null
    $zip = Join-Path $work 'new.zip'
    Invoke-WebRequest $url -OutFile $zip -Headers @{ 'User-Agent' = 'COOP-Fallout' } -UseBasicParsing -TimeoutSec 300
    if ((Get-FileHash $zip -Algorithm SHA256).Hash -ne $sum) { throw 'The download is damaged.' }
    Expand-Archive $zip (Join-Path $work 'new') -Force
    $new = Get-ChildItem (Join-Path $work 'new') -Directory | Select-Object -First 1
    foreach ($need in 'files\Data\F4SE\Plugins\F4Multiplayer.dll', 'tools\Install.ps1', 'tools\Play.ps1') {
        if (-not $new -or -not (Test-Path (Join-Path $new.FullName $need))) { throw "The download has no $need." }
    }

    # The new version installs itself first; only then does it take this folder's place.
    $run = { param($Script) & "$env:SystemRoot\System32\WindowsPowerShell\v1.0\powershell.exe" -NoProfile -ExecutionPolicy Bypass -File $Script | Out-Host; $LASTEXITCODE }
    if ((& $run (Join-Path $new.FullName 'tools\Install.ps1')) -ne 0) {
        Write-Host 'The new version could not be installed. Putting yours back.'
        [void](& $run (Join-Path $PSScriptRoot 'Install.ps1'))
        return $false
    }
    # Everything but the downloads folder and the shortcut that is running now (Windows reads it line by line as it runs).
    Get-ChildItem $new.FullName | Where-Object { $_.Name -notin 'downloads', '2 - Play Co-op.cmd' } | ForEach-Object { Copy-Item -LiteralPath $_.FullName $here -Recurse -Force }
    [IO.File]::WriteAllText((Join-Path $PSScriptRoot 'version.txt'), "$($best.Version)")
    Write-Host "Co-op is now $($best.Version)."
    return $true
} catch {
    Write-Host "No update this time ($($_.Exception.Message)) Starting the version you have."
    return $false
} finally {
    if ($work -and (Test-Path $work)) { Remove-Item -Recurse -Force $work -ErrorAction SilentlyContinue }
}
