# Shared by COOP Fallout's scripts.
function Find-Fallout4 {
    $roots = @()
    $steam = (Get-ItemProperty 'HKCU:\Software\Valve\Steam' -ErrorAction SilentlyContinue).SteamPath
    if ($steam) {
        $roots += $steam
        $list = Join-Path $steam 'steamapps\libraryfolders.vdf'
        if (Test-Path $list) { $roots += [regex]::Matches((Get-Content $list -Raw), '"path"\s+"([^"]+)"') | ForEach-Object { $_.Groups[1].Value.Replace('\\', '\') } }
    }
    foreach ($r in $roots) { $g = Join-Path $r 'steamapps\common\Fallout 4'; if (Test-Path -LiteralPath (Join-Path $g 'Fallout4.exe')) { return (Get-Item $g).FullName } }
    throw 'Fallout 4 was not found. Install it in Steam first.'
}
function Wait-Steam {
    if (-not (Get-Process steam -ErrorAction SilentlyContinue)) { 'Starting Steam...'; Start-Process 'steam://open/main' }
    foreach ($i in 1..90) {
        if ((Get-ItemProperty 'HKCU:\Software\Valve\Steam\ActiveProcess' -ErrorAction SilentlyContinue).ActiveUser) { return }
        Start-Sleep -Seconds 1
    }
    throw 'Steam is not signed in. Sign in, then try again.'
}
function Set-Ini([string]$Path, [string]$Section, [hashtable]$Values) {
    $lines = [System.Collections.Generic.List[string]]::new()
    if (Test-Path $Path) { $lines.AddRange([string[]]@(Get-Content $Path)) }
    $start = -1
    for ($i = 0; $i -lt $lines.Count; $i++) { if ($lines[$i].Trim() -ieq "[$Section]") { $start = $i; break } }
    if ($start -lt 0) { $lines.Add("[$Section]"); $start = $lines.Count - 1 }
    foreach ($k in $Values.Keys) {
        $found = $false
        for ($i = $start + 1; $i -lt $lines.Count -and -not $lines[$i].StartsWith('['); $i++) {
            if ($lines[$i] -match "^\s*$([regex]::Escape($k))\s*=") { $lines[$i] = "$k=$($Values[$k])"; $found = $true; break }
        }
        if (-not $found) { $lines.Insert($start + 1, "$k=$($Values[$k])") }
    }
    Set-Content $Path $lines -Encoding ASCII
}
# "key = value" lines of the mod's own settings file; the rest of the file stays as it is.
function Set-Key([string]$Path, $Values) {
    $text = if (Test-Path $Path) { [IO.File]::ReadAllText($Path) } else { '' }
    foreach ($k in $Values.Keys) {
        $line = "$k = $($Values[$k])"
        $rx = [regex]"(?m)^[ \t]*$([regex]::Escape($k))[ \t]*=[^\r\n]*"
        if ($rx.IsMatch($text)) { $text = $rx.Replace($text, $line.Replace('$', '$$'), 1) } else { $text += "$line`r`n" }
    }
    [IO.File]::WriteAllText($Path, $text, [Text.UTF8Encoding]::new($false))
}
