# How COOP Fallout 2.3 was tested

| What | Result |
|---|---|
| Automated tests | 6,632 run. One timing check failed once on a busy PC, then passed 546 repeats |
| Player 2 talks to Sturges, with the host far away and beside them | Works, and the quest goes on for both players |
| Player 2 builds turrets and water pumps for the Sanctuary quest | They count in both games |
| Player 2 builds, both games close and start again | The pieces are still there |
| Dogmeat and Silver, with the players together and far apart | Each copy stays with the real dog |
| Nick Valentine followed by player 2 alone | He keeps walking |
| Opening a session saved with 2.2 | Works |

## Version 2.3.1

| What | Result |
|---|---|
| Automated tests | 6,633 run, 0 failed |
| Down with nobody helping: player 2 outdoors, the host indoors | After 45 seconds they wake up in Sanctuary |
| A friend helps before the time is up | They get up where they fell |

## Version 2.2

| What | Result |
|---|---|
| Automated tests | 6,430 run, 0 failed |
| Player 2 asks Dogmeat along while he is player 1's, with the players together and far apart | Silver comes, both players see him, Dogmeat stays |
| Talking to Silver, sending him home, asking for him again | Works, and there is only ever one Silver |
| Saving, closing both games, starting again and joining | Silver is still there, with his coat and name |
| Updating: a new version, none, no internet, a damaged download, turned off | Works, and the game's own version stays when something goes wrong |

## Version 2.1

| What | Result |
|---|---|
| Automated tests | 6,424 run, 0 failed |
| Two games at once on one PC, 25 minutes: 33 trips to towns, streets and indoor places, with fights and saves | Both players stayed connected, no crash, memory steady |
| Weather and forecast over several game days, indoors, saving and loading | Works, the same sky for both players |
| Giving an item to a friend | Works |
| Looting containers from both games | Works |
| Closing the game while connected | Works |

After those tests only the look of the snowflakes and ash changed; both were then checked in the game.

Version 2.0 was also played on two PCs.

## Not tried yet
- Versions 2.1 to 2.3 on two real PCs
- One player waiting or sleeping while the other plays
- How plants look in strong wind
- Fights with Silver, and the host as the one who gets him
- Both players at the same shopkeeper
- Whole missions from start to end
- More than two players
- Waking up in Goodneighbor and Bunker Hill after giving up
