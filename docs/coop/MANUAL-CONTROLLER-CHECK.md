# Manual controller check (about 5 minutes, needs two people or two hands)

Everything the automated tests did with controllers used **injected** input (the plugin pretending a pad was
pressed). That proves the routing inside the plugin, not that a real button press arrives. This check does.
Status until someone runs it: **UNVERIFIED**.

## Before you start
1. Xbox controller plugged in; DualSense paired over Bluetooth and switched on (PS button, light bar on).
2. Double-click **COOP Fallout**. In each half press a button at the title, then CONTINUE.

## Telemetry line (optional, shows what the plugin receives)
In a PowerShell window: `tools\devctl.ps1 1 pad` and `... 2 pad`.
Expected with both connected and nothing pressed:
`player 1 pad on ... xbox true ...` and `player 2 pad on ... hid true (DualSense Bluetooth) ...`.
Hold a button and run it again: `buttons` changes (A/Cross 1000, B/Circle 2000, X/Square 4000, Y/Triangle 8000,
Start/Options 0010, Back/Create 0020, LB/L1 0100, RB/R1 0200, L3 0040, R3 0080, d-pad up 0001, down 0002,
left 0004, right 0008); `lx ly rx ry` follow the sticks.

## The check (tick each line for each controller; the OTHER half of the screen must not react)
| # | Do this | Expect | Xbox = top | DualSense = bottom |
|---|---|---|---|---|
| 1 | Left stick all directions | character walks; other half does not move | [ ] | [ ] |
| 2 | Right stick | view turns; other half does not turn | [ ] | [ ] |
| 3 | Right trigger with a gun out | fires | [ ] | [ ] |
| 4 | Left trigger | aims | [ ] | [ ] |
| 5 | A / Cross on a door or container | opens / interacts | [ ] | [ ] |
| 6 | Y / Triangle | jumps | [ ] | [ ] |
| 7 | X / Square (tap, hold) | reloads, holsters | [ ] | [ ] |
| 8 | B / Circle | Pip-Boy opens and closes; other half keeps playing | [ ] | [ ] |
| 9 | Click left stick while running | sprints | [ ] | [ ] |
| 10 | Click right stick | sneaks | [ ] | [ ] |
| 11 | LB / L1 | VATS | [ ] | [ ] |
| 12 | RB / R1 | melee bash / grenade | [ ] | [ ] |
| 13 | D-pad | favourites / weapon selection | [ ] | [ ] |
| 14 | Start / Options | pause menu, navigate it with stick and A/Cross | [ ] | [ ] |
| 15 | Back / Create (touchpad button) | changes view | [ ] | [ ] |

## Reconnect
16. Switch the DualSense off (hold PS 10 s) while in the world: the bottom half just stops responding, no
    pop-up should take over either half. Switch it on again: control returns within a few seconds. [ ]
17. Unplug and re-plug the Xbox controller: same for the top half. [ ]

## If something fails
Note the line number and what happened, and run `tools\devctl.ps1 <1|2> pad` while holding the button; the
output says whether the press reached the plugin (then the game mapping is at fault) or not (then the device
reading is).
