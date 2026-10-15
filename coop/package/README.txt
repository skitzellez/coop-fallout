COOP Fallout - Fallout 4 co-op for two PCs
==========================================
github.com/skitzellez/coop-fallout   (by Skitzelles, built on F4Multiplayer by Jolley71717, GPL-3.0-or-later)

Early software: back up your saves first, and keep more than one save while you play.
No game files are included. Every player needs their own Fallout 4 on Steam.

WHAT EVERY PC NEEDS
  - Fallout 4 version 1.11.240 on Steam, started once normally. Do not let Steam update only one PC.
  - 7-Zip (7-zip.org), only to unpack F4SE during installation.
  - In the "downloads" folder here (free from Nexus Mods):
      F4SE 0.7.9           f4se_0_07_09.7z                     nexusmods.com/fallout4/mods/42147
      Address Library      the zip for Fallout 4 1.11.240      nexusmods.com/fallout4/mods/47327
  - The same add-ons on every PC (Creation Club content included).

INSTALL (on every PC)
  1. Close Fallout 4.
  2. Double-click "1 - Install.cmd". It adds F4SE, the Address Library and the co-op plugin to the
     Fallout 4 folder, then checks the PC: every line should say "ok". Nothing Steam installed is changed.

PLAY
  3. Host PC: double-click "2 - Host a game.cmd". It shows this PC's address. The first time, Windows asks
     whether Fallout 4 may accept connections: choose Allow for private networks.
  4. Other PC: start Steam, double-click "3 - Join a game.cmd" and type the host's address.
  5. In each game: CONTINUE (or NEW). When both are in the world, the games join by themselves
     ("Multiplayer: connected" top left). Save in each game separately.

  Saves: the host's co-op saves go to Documents\My Games\Fallout4\Saves\Coop_P1, the other PC's to
  ...\Saves\Coop_P2. Your normal saves are never touched.

WHAT THE HOST DECIDES FOR EVERYONE
  - Difficulty: change it on the host in Settings > Gameplay; the other game follows within seconds.
    (Survival is not switched automatically.)
  - Kill XP: both players get the full XP of each other's kills (fXpShare in the host's F4Multiplayer.ini).
  - Friendly fire and reviving: the host's F4Multiplayer.ini.

NO GUN, NO PIP-BOY
  A character that left Vault 111 without playing the opening has no Pip-Boy and cannot draw a weapon. The game
  repairs that by itself about 20 seconds after you are in the world. To do it at once, with the game running:
  "Fix my character (no gun or Pip-Boy).cmd". It does not hand out weapons.

ONLINE
  Works today with a forwarded port (UDP 7779 to the host PC) or a VPN such as Tailscale or ZeroTier (use the
  VPN address). Built-in online play, with no ports or VPNs, is coming soon.

UPDATING
  Both PCs must run the same build. Close Fallout 4, unzip the new release in place of this folder, run
  "1 - Install.cmd" again. Your saves are left alone.

GOING BACK
  "Uninstall.cmd" removes every file "1 - Install.cmd" added (listed in installed-files.txt).

"Check this PC.cmd" lists anything missing. TROUBLESHOOTING.txt covers what can go wrong.
MANIFEST.txt lists every file in this package with its SHA-256 checksum.
