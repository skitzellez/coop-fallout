# Copyright (c) 2026 Skitzelles - part of COOP Fallout (fork of F4Multiplayer). GPL-3.0-or-later; see LICENSE.
# Creature movement and attacks as seen from the other screen: an enemy attacks Player 1 in
# Player 1's game; Player 2's copy of it must stay with it, play its attacks and walk rather
# than glide, and Player 1's stand-in must flinch. Needs both players together in an exterior.
param([string]$Log, [int]$Seconds = 16)
. "$PSScriptRoot\TestLib.ps1"
$kinds = [ordered]@{ 'wild mongrel' = 'Wild Mongrel'; 'feral ghoul' = 'Feral Ghoul'; 'mole rat' = 'Mole Rat'; 'raider' = 'Raider' }
foreach ($p in 1, 2) { DevAll $p @('console player.modav health 50000', 'console player.resethealth') }
$stand1 = Field (Net 2) "puppet=(\S+)"
foreach ($kind in $kinds.Keys) {
    $base = Field (Dev 1 "findnpc $($kinds[$kind])") "([0-9A-F]{8}) '$($kinds[$kind])'"
    $made = Dev 1 "spawn $base 350"
    $orig = Field $made 'ref=([0-9A-F]{8})'
    DevAll 1 @("console $orig.modav health 50000", "console $orig.resethealth")
    $net = ''; $copy = ''
    if (-not (WaitUntil { $script:net = NetOf 1 $orig; $script:net -and ($script:copy = LocalOf 2 $script:net) } 12)) { Result "creature ${kind}" 'FAIL' 'no copy appeared'; continue }
    Start-Sleep 2
    $hp0 = [double](Field (Dev 1 'pos') 'hp=(\S+)')
    $flinch0 = [int](Field (Dev 2 'attacks') 'played=(\d+)')
    Dev 2 "triggers $copy" | Out-Null
    Dev 1 "triggers $orig" | Out-Null
    $gaps = @(); $turn = @()
    $end = (Get-Date).AddSeconds($Seconds); $n = 0
    while ((Get-Date) -lt $end) {
        $a = Dev 1 "refinfo $orig"; $b = Dev 2 "refinfo $copy"
        $gaps += Gap (Pos $a) (Pos $b)
        $ra = [double](Field $a 'rz=(\S+)'); $rb = [double](Field $b 'rz=(\S+)')
        $d = [Math]::Abs($ra - $rb); if ($d -gt 180) { $d = 360 - $d }; $turn += [int]$d
        if (++$n -eq 4) { MoveTo 2 (RefPos 2 $copy) 350 200 60; Start-Sleep -Milliseconds 300; Face 2 (RefPos 2 $copy) 50; Start-Sleep -Milliseconds 400; Shot "creature_$($kind -replace ' ', '_')" }
        Start-Sleep -Milliseconds 700
    }
    $seen = (Dev 2 'triggers') -split ' ' | Where-Object { $_ }
    $own = (Dev 1 'triggers') -split ' ' | Where-Object { $_ }
    $ownAttacks = @($own | Where-Object { $_ -notmatch '^\(' -and $_ -match 'attack|melee|bite|lunge|claw' }).Count
    $ownMoves = @($own | Where-Object { $_ -notmatch '^\(' -and $_ -match '^(To|walk|run|MoveStart|moveStart|sprint)' }).Count
    $attacksPlayed = @($seen | Where-Object { $_ -notmatch '^\(' -and $_ -match 'attack|melee' }).Count
    $attacksRefused = @($seen | Where-Object { $_ -match '^\(' -and $_ -match 'attack|melee' }).Count
    $movesPlayed = @($seen | Where-Object { $_ -notmatch '^\(' -and $_ -match '^(To|walk|run|MoveStart|moveStart|sprint)' }).Count
    $pup = (Dev 2 'puppets') -split '\] \[' | Where-Object { $_ -match $copy } | Select-Object -First 1
    $hp1 = [double](Field (Dev 1 'pos') 'hp=(\S+)')
    $maxGap = ($gaps | Measure-Object -Maximum).Maximum
    $avgTurn = [int](($turn | Measure-Object -Average).Average)
    Check "creature ${kind}: copy stays with the original" ($maxGap -lt 200) "largest gap $maxGap units over $Seconds s (samples $($gaps -join ', ')); facing differs by $avgTurn degrees on average"
    if ($ownAttacks -eq 0) { Result "creature ${kind}: attacks play on the other screen" 'UNVERIFIED' "the creature never attacked in its own game during the $Seconds s (its moves there: $(($own | Group-Object | Sort-Object Count -Descending | Select-Object -First 6 | ForEach-Object { $_.Name }) -join ' '))" }
    else { Check "creature ${kind}: attacks play on the other screen" ($attacksPlayed -ge 1) "the original made $ownAttacks attack moves; the copy played $attacksPlayed and refused $attacksRefused; Player 1's health $hp0 -> $hp1" }
    if ($ownMoves -eq 0) { Result "creature ${kind}: copy walks rather than glides" 'UNVERIFIED' 'the creature did not walk anywhere in its own game during the test' }
    else { Check "creature ${kind}: copy walks rather than glides" ($movesPlayed -ge 1) "movement changes the copy accepted: $movesPlayed; walk state $((Field $pup '(moveStart=\S+)')) $((Field $pup '(gait=\S+?)\]?$'))" }
    $top = ($seen | Group-Object | Sort-Object Count -Descending | Select-Object -First 10 | ForEach-Object { "$($_.Name)x$($_.Count)" }) -join ' '
    "           what the copy was told: $top"
    Dev 1 "console $orig.kill" | Out-Null
    Start-Sleep 2
}
$flinches = Field (Net 2) 'flinches=(\d+)'
"stand-in hit reactions in P2 so far: flinch counter '$flinches', attacks played $(Field (Dev 2 'attacks') 'played=(\d+)')"
if ($Log) { SaveResults $Log }
