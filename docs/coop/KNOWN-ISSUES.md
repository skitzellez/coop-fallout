# Known issues and limits

Honest list. "Not proven" means nobody has seen it work, not that it is known to be broken.

## Needs a person (nothing automated can prove these)
- **Real controller presses.** Every controller test injected input inside the plugin. The Xbox pad was detected by
  Player 1's game; the DualSense was **not connected** during testing, so Player 2's real device was never read.
  Procedure: [MANUAL-CONTROLLER-CHECK.md](MANUAL-CONTROLLER-CHECK.md).
- **The opening on this build.** New game -> character creation -> leaving Vault 111 -> the two players meeting was
  played through in earlier sessions (older build). It was not replayed on the final build: the automated tests
  load copies of existing saves. Starting, title screen and loading saves were tested on the final build.
- **How it looks.** Animation checks were made from still frames and from which animation triggers the copy
  accepted, not by a person watching play.
- **Two PCs.** Played on two PCs on the same home network. Internet play works with a forwarded port or a
  VPN today; built-in online play is being worked on.

## Limits of the design (not bugs to be fixed quickly)
- **Two games, two worlds kept in step.** Each game rolls its own random loot and its own random encounters.
  Runtime-created enemies are now copied to the other game, so nobody is attacked by something invisible - but
  if both games roll an encounter at the same spot you get both groups. Containers start with each game's own
  random contents; what is shared is every change made after that (take 3, put 5), not the starting contents.
- **Copies wear what the original carried, give or take.** A copy gets the original's inventory; the game may
  still equip a different piece of it (a ghoul's limb variants, a raider's frame variant).
- **Health of an enemy is shared as a fraction** of its maximum, and only when a player hurts it. Enemies hurting
  each other in one game are not reported until one dies.
- **Mole rats under ground.** The Red Rocket mole rats come to life in both games when one game's trigger fires,
  and a copy follows its original exactly. No mole rat could be made to actually attack during testing (in its
  own game either), so the mole rat *attack animation* on the other screen is not proven. Dogs, ghouls and
  raiders are.
- **Four-legged copies** are put back into their owner's gait several times a second; the copy accepted roughly a
  third of those in tests. They walk and run, but a short glide after a turn or an attack is possible.
- **A stand-in with its weapon out turns to where it runs** (it has no side-step animation to play) and only keeps
  the player's aim for 1.5 s after a shot or swing. A real character would side-step facing forward.
- **Menus.** A menu still stops only that player's game (Fallout 4 cannot run with the Pip-Boy open). What changed:
  the enemies that game was running are handed to the other game at once, the paused player's name tag says
  "(in a menu)", and they take no damage while stopped. That last part means opening the Pip-Boy is a way to be
  safe for a moment, as in single-player. A fully shared pause was judged worse (either player could freeze the
  other at will).
- **VATS** slows time in one game only. Enemies that game runs move slowly for the other player meanwhile;
  damage taken from the other game during VATS is scaled the way the game scales it. Not reworked, lightly tested.
- **The host's loading screens** stop the session for everyone for their length (the server lives inside the
  host's game). The other player's enemies run on their own AI meanwhile and are picked up again afterwards.
- **Loading an older save** while in a session: what you took from shared containers after that save is gone from
  the container (the session remembers it was taken) and is not in your loaded inventory. Nothing is duplicated;
  those items are lost. What you put in comes out of your inventory.
- **Dying.** A lethal hit puts a player down for 45 s; the other player standing next to them for 2 s gets them up
  at 30% health. If nobody helps, the game reloads that player's last save as usual, which rewinds only that
  player.
- **Quests** are each player's own, apart from the side-quest stages the original mod shares. Settlement and
  workshop building is not shared at all (each game keeps its own).
- **Sleeping and waiting** change the clock in one game; the first player's clock is the session's. Not retested.
- **Enemies switched off by a script** in one game (rather than killed) stay in the other.
- **Fast travel / teleport** works per player; the other sees them vanish and reappear. A stand-in left behind by
  a teleport used to stay as a stray "Settler" - fixed, and strays from older saves are removed when seen.

## Things that went wrong during testing and what was done
- The game closed (no Windows crash record) when a save was made within about half a second of a copy of a
  runtime enemy appearing. Cause found by elimination: mirrored actors were told to re-pick their AI package
  right before the save. Changed; 14 immediate saves in a row afterwards without a failure. Because it was
  intermittent, treat it as *probably* fixed, and keep more than one save.
- One game closed once when the test teleported a player by console during a conversation. Not reproduced; console
  teleports are a test tool, not something you do in play.
- **The "Your health is low!" box did turn up by itself** in test players.
  It stops that player's game until they press A, like any message box. Measured while it
  was open: the session stayed connected, the enemies that game was running were handed to the other game, and
  after A the game carried on. It also explained three failures of the first full run of the suite (the test's
  console commands waited behind the box). The tests now give the test players a lot of health; the box itself
  is left alone - it is the game's, and it is shown once per character.
- **God mode (`tgm`) does not protect against the other game.** What hits your stand-in in the other player's
  game is passed on to you directly. Only matters if you use the console.
- **One game closed 27 minutes into the first one-hour run**, with no Windows crash record. The test had just
  teleported Player 2 to Player 1's coordinates while they were in different places (one inside the museum, one
  outside), which put Player 2 under the ground, falling, for three minutes. Replaying exactly that for two
  minutes did not close the game (the game put the player back by itself). Not explained. Since then the plugin
  writes `F4Multiplayer_p<n>_crash.log` (fatal exceptions with call stack, and the game's own exit calls), so
  the next closure leaves evidence; the test no longer teleports across places.

- The second one-hour run passed (61 minutes, nothing in the crash logs).
- **Slow quit, once:** at the end of the suite one game was still running 30 s after being asked to quit. Not
  reproduced (15 s both times since).
- **A fourth mole rat** was counted near Player 1 once at Red Rocket (three expected). Not explained, not seen again.
  If you ever see an enemy twice at the same spot, that is this.
- **Corpse loot totals** differed by 1-7 caps between the two games in two of four checks during the one-hour run;
  the amounts taken matched. Starting contents of a corpse can differ between the games (see above).
- Three recovery checks failed in one suite run and passed in two others; cause not shown.

## Not done
- No change to Windows Firewall, router, Steam accounts or the second PC.
- Internet play is documented, not set up.

## Host rules and the starting-kit repair (2026-10-10)
- **Only kill XP is shared** (now in full, `fXpShare = 1`, the host's figure). Quest, discovery, lock-picking,
  crafting and speech XP stay with the player who earned them, so levels can still drift apart a little.
- **Difficulty follows the host** by changing the joining game's own difficulty setting, which the game writes to
  that PC's `Fallout4Prefs.ini` when it closes. The joining player's single-player games start on that difficulty
  afterwards until they change it back in the menu. Survival is never switched automatically (only a message).
- **Starting-kit repair** gives back a missing Pip-Boy and releases controls that stay locked for 20 s with no
  scene, menu or seat to explain it. It does not hand out weapons or ammunition and does not touch quests: a
  character pulled out of the vault by console still has whatever quest state that left behind.
  Tested with a lock made by the plugin itself and a Pip-Boy removed by console, not with a real skipped opening.
- The Host/Join launcher now starts Steam itself and waits until it is signed in. Started while Steam was still
  signing in (right after the PC starts), the game closed within seconds - that was the "host will not start".
