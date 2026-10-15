# How COOP Fallout was tested

## Two PCs on the same network
Played with one PC hosting (`2 - Host a game.cmd`) and the other joining by address (`3 - Join a game.cmd`) on a
home network: the two games connected and the two players played together.

## Automated suite (one PC, split-screen)
`coop/tools/Test-All.ps1` starts two games on one PC, loads throw-away copies of co-op saves and drives both games
through the plugin's developer channel (console commands and an injected controller). It proves the
synchronisation code; it does not prove how play feels, and it does not press a real controller.

| Result | Count |
|---|---|
| Passed | 121 |
| Failed | 1 (one game was still running 30 s after being asked to quit; it quit within 15 s in later runs) |
| Not provable by a script | 4 (real controller presses, how animations look to a person) |

| # | Area | Result |
|---|---|---|
| 1 | Start-up: two games start and reach the world | Passed |
| 2 | Player identity and load-order check | Passed |
| 3 | Controllers kept apart (each game reads only its own pad) | Passed with injected input; real pads: see the [controller check](MANUAL-CONTROLLER-CHECK.md) |
| 4 | Players see each other at the reported place | Passed |
| 5 | Enemies created while playing (ghoul, raider, dog, mole rat) are copied, follow, share gear, damage, death and loot | 48/48 |
| 6 | Their life cycle across saves, loads, walking away and coming back | 7/7 |
| 7 | Partial loot from containers and corpses | Passed |
| 8 | Scripted encounters switched on in one game come on in the other | 7/7 |
| 9 | Menus and pause: the other game keeps running and takes over the enemies | 8/8 |
| 10 | Creature attacks shown on the other screen | Passed for dogs, ghouls and raiders; mole rat attacks not seen |
| 11 | Player health, down and revive | 6/6 |
| 12 | Doors and loading doors | 5/5 |
| 13 | Save and load (own folders, nothing written to single-player saves, nothing duplicated) | 9/9 |
| 14 | Performance | 60 fps in both games while exploring and fighting |
| 15 | Connection recovery (a hang, either game killed and restarted) | 10/10 |
| 16 | Shutdown and restoring the normal game settings | Restore passed; one slow quit (above) |

## One hour in real time
`coop/tools/Test-Soak60.ps1`: 61 minutes with fights, loot, menus, travel between places, saves, loads, downs and
revives, and equipment changes. At the end both games still saw each other and shared loot and kills. Nothing in
either crash log. An earlier attempt ended at minute 27 when the test put a player under the ground; that test
step was changed and a crash log was added to the plugin because of it.

## What still needs a person
- Real controller presses in split-screen ([controller check](MANUAL-CONTROLLER-CHECK.md)).
- How movement and fights look while playing (the suite checks positions and animation triggers, not looks).
- Longer sessions and more places.
