# Copyright (c) 2026 Skitzelles - part of COOP Fallout (fork of F4Multiplayer). GPL-3.0-or-later; see LICENSE.
# Repairs a co-op character that cannot draw a weapon or open the Pip-Boy (it left Vault 111 without the
# opening being played through). The game does this by itself about 20 seconds after you are in the world;
# this does it at once. The game must be running and in the world (after CONTINUE).
#   Fix-Character.ps1            the joining PC's player (Player 2)
#   Fix-Character.ps1 -Player 1  the host's player
param([int]$Player = 2)
try { & (Join-Path $PSScriptRoot 'devctl.ps1') $Player 'kit fix' | Select-Object -Last 1 }
catch { "Could not reach Player $Player's game: $($_.Exception.Message)"; 'Start the game with the co-op launcher, choose CONTINUE, wait until you can move, then run this again.' }
