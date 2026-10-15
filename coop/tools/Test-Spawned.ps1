# Copyright (c) 2026 Skitzelles - part of COOP Fallout (fork of F4Multiplayer). GPL-3.0-or-later; see LICENSE.
# Runtime-created enemies: one game creates an actor, the other must get a copy that follows it,
# takes damage, dies and can be looted. Needs a running test session with both players together.
#   Test-Spawned.ps1 [-Owner 1]         the player whose game creates the actors
param([int]$Owner = 1, [string]$Log)
. "$PSScriptRoot\TestLib.ps1"
Sturdy
$other = 3 - $Owner
$kinds = [ordered]@{ 'feral ghoul' = 'Feral Ghoul'; 'raider' = 'Raider'; 'wild mongrel' = 'Wild Mongrel'; 'mole rat' = 'Mole Rat' }

foreach ($p in 1, 2) { DevAll $p @('console player.modav health 20000', 'console player.resethealth') }
foreach ($kind in $kinds.Keys) {
    # A base NPC with exactly this name.
    $found = Dev $Owner "findnpc $($kinds[$kind])"
    $base = Field $found "([0-9A-F]{8}) '$($kinds[$kind])'"
    if (-not $base) { Result "spawn $kind" 'UNVERIFIED' "no base NPC named '$($kinds[$kind])'"; continue }
    $made = Dev $Owner "spawn $base 300"
    $orig = Field $made 'ref=([0-9A-F]{8})'
    $net = ''; $copy = ''
    $ok = WaitUntil { $script:net = NetOf $Owner $orig; $script:net -and ($script:copy = LocalOf $other $script:net) } 12
    Check "spawn ${kind}: copy appears" $ok "base $base, original $orig in P$Owner, network ID $net, copy '$copy' in P$other"
    if (-not $ok) { Dev $Owner "console $orig.kill" | Out-Null; continue }

    # The copy follows the original.
    Start-Sleep 3
    $gaps = 1..5 | ForEach-Object { Start-Sleep -Milliseconds 800; Gap (RefPos $Owner $orig) (RefPos $other $copy) }
    $puppeted = (Dev $other 'net status') -match 'puppeted=[1-9]'
    Shot "spawned_$($kind -replace ' ', '_')"
    Check "spawn ${kind}: copy follows" ((($gaps | Measure-Object -Maximum).Maximum -lt 150) -and $puppeted) "gap in game units over 4 s: $($gaps -join ', ')"

    $gearA = (Dev $Owner "equipped $orig") -replace '^drawn=\S+ ?', ''
    $gearB = (Dev $other "equipped $copy") -replace '^drawn=\S+ ?', ''
    $namesA = [regex]::Matches($gearA, "[0-9A-F]{8} '([^']*)'") | ForEach-Object { $_.Groups[1].Value } | Where-Object { $_ } | Sort-Object -Unique
    $namesB = [regex]::Matches($gearB, "[0-9A-F]{8} '([^']*)'") | ForEach-Object { $_.Groups[1].Value } | Where-Object { $_ } | Sort-Object -Unique
    Check "spawn ${kind}: copy wears the same" (($namesA -join '|') -eq ($namesB -join '|')) "named gear, original: [$($namesA -join ', ')] copy: [$($namesB -join ', ')]"

    # The other player hurts the copy with real shots: the original loses health.
    $before = Hp $Owner $orig
    DevAll $other @('console player.additem 4822 1', 'console player.additem 1f276 300', 'console player.equipitem 4822', 'draw on')
    Start-Sleep 2
    foreach ($k in 1..18) {
        $at = RefPos $other $copy
        MoveTo $other $at 200 0 10
        Start-Sleep -Milliseconds 300
        Face $other (RefPos $other $copy) $(if ($kind -in 'wild mongrel', 'mole rat') { 15 + 10 * ($k % 3) } else { 85 })
        Dev $other 'pad 0 0 0 0 0 1 0 150' | Out-Null
        Start-Sleep -Milliseconds 600
        if ((Hp $Owner $orig) -lt $before - 1 -or (IsDead $other $copy)) { break }
    }
    $after = Hp $Owner $orig
    Check "spawn ${kind}: other player's hits count" ($after -lt $before - 1 -or (IsDead $Owner $orig)) "original's health in P$Owner $before -> $after after P$other shot its copy"

    # It dies in one game: dead in both.
    $killer = if ($kind -in 'feral ghoul', 'wild mongrel') { $other } else { $Owner }
    $victim = if ($killer -eq $Owner) { $orig } else { $copy }
    Dev $killer "console $victim.kill" | Out-Null
    $bothDead = WaitUntil { (IsDead $Owner $orig) -and (IsDead $other $copy) } 10
    Check "spawn ${kind}: death is shared" $bothDead "killed in P$killer; dead in P${Owner}: $(IsDead $Owner $orig), in P${other}: $(IsDead $other $copy)"

    # Loot: put caps on both corpses' inventories, one player takes some, both agree.
    DevAll $Owner @("console $orig.additem f 30"); DevAll $other @("console $copy.additem f 30")
    Start-Sleep 1
    $a0 = Count $Owner $orig f; $b0 = Count $other $copy f
    Dev $other "move $copy 14 f A" | Out-Null
    $null = WaitUntil { ((Count $Owner $orig f) -eq $a0 - 10) -and ((Count $other $copy f) -eq $b0 - 10) } 10
    $a1 = Count $Owner $orig f; $b1 = Count $other $copy f
    Check "spawn ${kind}: corpse loot is shared" (($a0 - $a1) -eq 10 -and ($b0 - $b1) -eq 10) "caps on the corpse P$Owner $a0 -> $a1, P$other $b0 -> $b1 after P$other took 10"
}
"spawned state P${Owner}: $(Field (Net $Owner) '(spawned: [^<]*)')"
"spawned state P${other}: $(Field (Net $other) '(spawned: [^<]*)')"
if ($Log) { SaveResults $Log }
