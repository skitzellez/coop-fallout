<p align="center">
  <img src="docs/coop/banner.svg" alt="COOP Fallout" width="760">
</p>

<p align="center">
  <b>COOP Fallout: play Fallout 4 together.</b><br>
  Two players, two characters, one shared wasteland: split-screen on one PC, or two PCs on the same network.<br>
  <b>Early software: expect rough edges, and tell us about them.</b>
</p>

<p align="center">
  <a href="https://github.com/skitzellez/coop-fallout/releases"><img alt="Latest release" src="https://img.shields.io/github/v/release/skitzellez/coop-fallout?include_prereleases&label=release&color=2FDC7A"></a>
  <a href="https://github.com/skitzellez/coop-fallout/releases"><img alt="Downloads" src="https://img.shields.io/github/downloads/skitzellez/coop-fallout/total?color=0B7DDA"></a>
  <a href="LICENSE"><img alt="License: GPL-3.0-or-later" src="https://img.shields.io/badge/license-GPL--3.0--or--later-blue"></a>
  <img alt="Game: Fallout 4 1.11.240" src="https://img.shields.io/badge/Fallout%204-1.11.240-2FDC7A">
  <img alt="Needs: F4SE 0.7.9" src="https://img.shields.io/badge/needs-F4SE%200.7.9-555">
  <img alt="Status: early" src="https://img.shields.io/badge/status-early-orange">
  <a href="https://www.patreon.com/Skitzelles"><img alt="Patreon" src="https://img.shields.io/badge/Patreon-Skitzelles-F96854?logo=patreon&logoColor=white"></a>
</p>

<p align="center">
  <a href="https://github.com/skitzellez/coop-fallout/releases"><b>⬇️ Download</b></a> &nbsp;•&nbsp;
  <a href="#-installation"><b>🚀 Install</b></a> &nbsp;•&nbsp;
  <a href="#-how-it-works"><b>⚙️ How it works</b></a> &nbsp;•&nbsp;
  <a href="#-reporting-a-problem"><b>🐞 Report a problem</b></a> &nbsp;•&nbsp;
  <a href="https://www.patreon.com/Skitzelles"><b>❤️ Support</b></a>
</p>

---

COOP Fallout lets two people play Fallout 4 at the same time. Each player has their own character, inventory,
quests and saves, exactly like their own game, and the two games share one world: you see each other, fight the
same enemies, loot the same containers and open the same doors. It is built on the open-source
[F4Multiplayer](https://github.com/Jolley71717/F4Multiplayer) plugin by Jolley71717, with a co-op layer on top:
split-screen on one PC, host-decided rules, runtime enemies, shared melee, crash logs and one-click launchers.

> [!WARNING]
> **This is early software.** Back up your saves before you start, and keep more than one save while you play.
> The full list of what works and what doesn't is in [Known issues](docs/coop/KNOWN-ISSUES.md).

> [!IMPORTANT]
> **No game files are included, and none ever will be.** Every player needs their own copy of Fallout 4 on Steam.
> F4SE and the Address Library come from their own pages (links below), not from this project.

## 🎮 Ways to play

| | How | Status |
|---|---|---|
| 🖥️ **Two PCs, same network** | One PC hosts, the other joins by its address. Any controller, or keyboard and mouse. | ✅ Played on two PCs on a home network |
| 📺 **Split-screen, one PC** | Two copies of the game run at once, top half and bottom half, one controller each. | ✅ Tested on one PC (automated suite and a one-hour run) |
| 🌍 **Online** | Works today with a forwarded port (UDP 7779) or a VPN such as Tailscale or ZeroTier. Built-in online play, with no ports or VPNs, is coming soon. | 🔜 Coming soon |

## ✨ Features

| | |
|---|---|
| 👥 **See each other** | The other player appears in your world wearing their gear, with a name tag, moving, jumping, sneaking and fighting. |
| ⚔️ **Shared fights** | Enemies, their health and their deaths are shared, including enemies that appear while you play. Melee swings, bites and punches show in both games. |
| 🎒 **Shared loot** | Take 3 caps from a container and the other player sees 3 fewer. Corpses, containers, pickups, doors and locks stay in step. |
| 🩹 **Down, not dead** | A lethal hit knocks you down for 45 seconds. Your friend stands next to you for 2 seconds and you're back up at 30% health. |
| 🎯 **The host decides** | Difficulty, kill XP (shared in full by default) and reviving are the host's settings; the other game follows within seconds. |
| ⏸️ **Menus don't freeze the other player** | Open the Pip-Boy and only your game stops. The enemies your game was running are handed to the other game straight away. |
| 💾 **Your own saves** | Co-op saves go to their own folders (`Saves\Coop_P1`, `Saves\Coop_P2`). Your normal single-player saves are never touched. |
| 🛟 **Recovers by itself** | If one game closes or the connection drops, start it again and it rejoins on its own. |
| 🧰 **One-click tools** | Install, check, host, join, repair a character and uninstall, each a double-click. Uninstall removes exactly what Install added. |
| 🧾 **Crash logs** | If a game closes, the plugin writes a crash log with what happened, so problems can be fixed. |

## 📋 Requirements

- **Fallout 4 version 1.11.240** on Steam, on every PC (don't let Steam update only one of them)
- **[F4SE 0.7.9](https://www.nexusmods.com/fallout4/mods/42147?tab=files)** (`f4se_0_07_09.7z`)
- **[Address Library for F4SE Plugins](https://www.nexusmods.com/fallout4/mods/47327?tab=files)**, the 1.11.240 file
- **[7-Zip](https://www.7-zip.org)**, only to unpack F4SE during installation
- **The same add-ons on every PC** (Creation Club content included). The games compare their load order and
  refuse to join if it differs.
- Windows 10 or 11, PowerShell (built in)

## 🚀 Installation

Do this on **every PC** that will play.

1. Download the latest **COOP-Fallout** zip from [Releases](https://github.com/skitzellez/coop-fallout/releases)
   and unzip it anywhere (the Desktop is fine).
2. Put the two downloads, `f4se_0_07_09.7z` and the Address Library zip for 1.11.240, into its `downloads` folder.
3. Close Fallout 4 and double-click **`1 - Install.cmd`**. It adds F4SE, the Address Library and the co-op plugin to
   your Fallout 4 folder, then checks the PC. Every line should say `ok`. Nothing Steam installed is changed.

## 🕹️ Playing on two PCs

1. **Host PC:** double-click **`2 - Host a game.cmd`**. It shows this PC's network address. The first time,
   Windows asks whether Fallout 4 may accept connections: choose **Allow** for **private networks**.
2. **Other PC:** double-click **`3 - Join a game.cmd`** and type the host's address.
3. In each game choose **CONTINUE** (or **NEW** for a fresh character). Once both of you are in the world, the two
   games join by themselves and show *"Multiplayer: connected"* in the top left.
4. Save in each game separately. Start and continue co-op sessions from saves made at roughly the same point.

Both PCs must run the same COOP Fallout build. If they don't, the join is refused with a "version" message.

## ⚙️ How it works

```
   PC 1 (host)                                  PC 2
 ┌──────────────────────┐   UDP 7779   ┌──────────────────────┐
 │ Fallout 4 + F4SE     │◄────────────►│ Fallout 4 + F4SE     │
 │  COOP plugin         │              │  COOP plugin         │
 │  + the session server│              │                      │
 │ Player 1 · Coop_P1   │              │ Player 2 · Coop_P2   │
 └──────────────────────┘              └──────────────────────┘
```

- **Two games, one world kept in step.** Each player runs their own copy of Fallout 4. The plugin (an F4SE plugin,
  `F4Multiplayer.dll`) sends what happens in one game to the other: where each player is and what they wear, the
  enemies, their health and deaths, loot, doors, locks and side-quest progress.
- **The host's game is the server.** The host PC's plugin runs a small session server inside the game. The other
  game connects to it over UDP port 7779 (the [ENet](http://enet.bespin.org) library).
- **Who runs each enemy.** Every enemy is run by one game at a time (its "owner"), and the other game shows a copy
  that follows it. Ownership moves when a player opens a menu, loads or walks away, so an enemy never freezes.
- **Enemies that appear while you play** (random encounters, spawned raiders) get a network ID and are copied to
  the other game, so nobody is attacked by something invisible.
- **Shared loot is counted, not copied.** Taking part of a stack sends the change, not the whole container, and the
  host settles it when both players grab the same thing at once.
- **Rules come from the host.** The host's game reports its difficulty, kill-XP share and revive setting; the
  other game follows them and is put back if changed there.
- **Split-screen** uses the same plugin: two copies of the game on one PC, each in half of the screen, connected
  over this PC only. Each copy reads only its own controller.

## 🧪 How it was tested

- **Two PCs on the same home network:** played with one PC hosting and the other joining.
- **Automated suite on one PC** (split-screen, two games): 121 checks passed, 1 failed (one slow quit, not seen
  again), 4 not provable by a script (they need a person, such as real controller presses). It covers start-up,
  players seeing each other, enemies created while playing, their life cycle across saves and loads, partial loot,
  scripted encounters, menus and pausing, creature attacks, health, downs and revives, doors, saving and loading,
  performance (60 fps in both games) and connection recovery.
- **A one-hour run** in real time: fights, loot, menus, travel, saves, loads and revives, with both games still
  connected and in step at the end.

Details: [Testing](docs/coop/TESTING.md) · [Known issues](docs/coop/KNOWN-ISSUES.md) ·
[Controller check](docs/coop/MANUAL-CONTROLLER-CHECK.md)

## 🧰 What's in the download

| File | What it does |
|---|---|
| `1 - Install.cmd` | Installs F4SE, the Address Library and the co-op plugin, then checks the PC |
| `2 - Host a game.cmd` | Starts Fallout 4 as the host and shows this PC's address |
| `3 - Join a game.cmd` | Starts Fallout 4 and joins the host at the address you type |
| `Check this PC.cmd` | Lists anything missing, and the plugin build (must match on both PCs) |
| `Fix my character (no gun or Pip-Boy).cmd` | Repairs a character that left Vault 111 without its Pip-Boy or controls |
| `Uninstall.cmd` | Removes exactly the files Install added |
| `files\` | The plugin (`F4Multiplayer.dll`) and its settings |
| `TROUBLESHOOTING.txt` | What to do when the two games don't connect |
| `MANIFEST.txt` | Every file with its SHA-256 checksum |

## 🗺️ Roadmap

- [x] Two PCs on the same network
- [x] Split-screen on one PC
- [x] Shared enemies, loot, doors and side quests
- [x] Host-decided difficulty, XP and revive
- [ ] **Built-in online play** (no ports, no VPN), coming soon
- [ ] Shared settlement building
- [ ] Real faces on the other player's character
- [ ] More than two players in co-op

## 🐞 Reporting a problem

Open an [issue](https://github.com/skitzellez/coop-fallout/issues) and attach the logs from
`Documents\My Games\Fallout4\F4SE\`: `F4Multiplayer_p1.log` (host) or `F4Multiplayer_p2.log` (joining PC), and
`F4Multiplayer_p<n>_crash.log` if a game closed. Say what you did just before it happened.

## 🙏 Credits

- **[F4Multiplayer](https://github.com/Jolley71717/F4Multiplayer)** by Jolley71717: the multiplayer plugin this is
  built on (GPL-3.0-or-later). Its original README is in [docs/UPSTREAM-README.md](docs/UPSTREAM-README.md).
- **[CommonLibF4](https://github.com/libxse/commonlibf4)**, **[F4SE](https://f4se.silverlock.org/)**, the
  **[Address Library](https://www.nexusmods.com/fallout4/mods/47327)** and **[ENet](http://enet.bespin.org)**.
- Co-op layer, launchers and testing: **Skitzelles**.

## 📜 License

GPL-3.0-or-later with the Modding and Linking exceptions, the same as F4Multiplayer: see [LICENSE](LICENSE) and
[EXCEPTIONS](EXCEPTIONS). The files changed from F4Multiplayer are listed in [CHANGES](docs/coop/CHANGES.md).

Fallout and Fallout 4 are trademarks of Bethesda Softworks LLC, a ZeniMax Media company. COOP Fallout is a fan-made
mod and is not affiliated with or endorsed by Bethesda or ZeniMax.
