<p align="center">
  <img src="docs/coop/banner.svg" alt="COOP Fallout" width="760">
</p>

<p align="center">
  <b>COOP Fallout: play Fallout 4 together.</b><br>
  Two players, two characters, one shared wasteland: on two PCs, or in split screen on one.<br>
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
  <a href="#-playing"><b>🕹️ Play</b></a> &nbsp;•&nbsp;
  <a href="#-reporting-a-problem"><b>🐞 Report a problem</b></a> &nbsp;•&nbsp;
  <a href="https://www.patreon.com/Skitzelles"><b>❤️ Support</b></a>
</p>

---

COOP Fallout lets you play Fallout 4 with a friend at the same time. Each of you has your own character, inventory and
saves, and the two games share one world: you see each other, fight the same enemies, loot the same containers and
stand under the same sky. It is built on the open-source [F4Multiplayer](https://github.com/Jolley71717/F4Multiplayer)
by Jolley71717, with a co-op layer on top.

> [!WARNING]
> **This is early software.** Back up your saves before you start, and keep more than one save while you play.
> What works and what doesn't is in [Known issues](docs/coop/KNOWN-ISSUES.md).

> [!IMPORTANT]
> **No game files are included, and none ever will be.** Every player needs their own copy of Fallout 4 on Steam.
> F4SE and the Address Library come from their own pages (links below), not from this project.

## 🆕 New in 2.3: player 2 gets a real part in the story

- **Quest talks for either player.** Sturges and others now talk to whoever stands with them, not only to the host
- **Player 2's builds stay.** The host's game saves soon after a friend builds
- **A better compass marker** for your friend: bigger, with name and distance, and red when they are down
- **People in towns** sit, sleep and stand in the same place for both of you
- **Dogmeat and Silver** each follow their own player, and snow falls all around you

From 2.2: Silver, a dog of your own when your friend already has Dogmeat, and automatic updates.

## 🌨️ Weather and starry nights

| | |
|---|---|
| ![A galaxy over the wasteland at night](docs/coop/shots/starry-night.jpg) | ![Snow in Sanctuary](docs/coop/shots/snow.jpg) |
| ![A blizzard in Sanctuary](docs/coop/shots/blizzard.jpg) | ![A rainbow over Sanctuary](docs/coop/shots/rainbow.jpg) |

- **A real forecast.** Fair days, then a front that builds up, breaks and clears, by the season of the game's calendar
- **Every kind of weather.** Snow, blizzards, thunderstorms, hail, fog, dust, ash, heat waves, rainbows, northern
  lights, and a tornado on the horizon
- **One sky for everyone**, however far apart you are. The host can pick the weather in the menu, or keep the game's own
- **Starry nights** with a whole galaxy overhead

Everything in each version is on the [Releases](https://github.com/skitzellez/coop-fallout/releases) page.

## 🎮 Ways to play

| | How |
|---|---|
| 🌍 **Two PCs, over Steam** | One player hosts, the other picks them from the Steam friends list. |
| 🖥️ **Two PCs, by address** | On the same network, or with a VPN or a forwarded port (UDP 7779). |
| 📺 **Split screen, one PC** | Two copies of the game run at once, one above the other, with a controller each. |

## ✨ Features

| | |
|---|---|
| 👥 **See each other** | Your friend's own face, hair, body and gear, with their name and health bar over their head. |
| ⚔️ **Shared fights** | Enemies, their health and their deaths are the same for both of you. |
| 🎒 **Shared loot, doors and locks** | What one of you takes is gone for the other. Doors, locks and pickups stay in step. |
| 🎁 **Trade** | Press `E` on your friend to give them an item. |
| 🩹 **Down, not dead** | While one of you is alive, the other never dies for good. Help them up, or use a Stimpak on them. |
| 🏘️ **Wake up in town** | Nobody near to help? Stop waiting and wake up in the nearest town you know. |
| ⭐ **Full XP for both** | Kills, discoveries, locks, hacking and crafting pay both of you, at any distance. |
| 🗺️ **Shared map** | A place one of you discovers is on both maps, ready for fast travel. |
| 🐕 **A dog each** | Dogmeat for one of you, Silver for the other. |
| 📜 **Quests** | When one of you accepts a quest, the other sees it on screen, however far away. |
| 🤝 **No friendly fire** | Your shots don't hurt your friend. The host can change it. |
| 🏎️ **Smoother picture** | An option for fast monitors, in the menu. |

## 📋 Requirements

- **Fallout 4 version 1.11.240** on Steam, on every PC
- **[F4SE 0.7.9](https://www.nexusmods.com/fallout4/mods/42147?tab=files)**
- **[Address Library for F4SE Plugins](https://www.nexusmods.com/fallout4/mods/47327?tab=files)**, the file for 1.11.240
- Windows 10 or 11

## 🚀 Installation

Do this on **every PC** that will play. Every PC needs the same COOP Fallout version.

1. Download the latest **COOP-Fallout** zip from [Releases](https://github.com/skitzellez/coop-fallout/releases)
   and unzip it anywhere (the Desktop is fine).
2. Put the F4SE and Address Library files in its `downloads` folder as they are. Don't unzip them.
3. Close Fallout 4 and double-click **`1 - Install.cmd`**. Nothing Steam installed is changed.

**Updates:** from version 2.2 on, `2 - Play Co-op` updates by itself. Coming from an older version, install the new one over
it once. To turn updates off, make a file named `no updates.txt` beside `2 - Play Co-op`.

## 🕹️ Playing

**On two PCs**
1. Both: double-click **`2 - Play Co-op.cmd`** and load your character, or start a new one. The opening in Vault 111 is
   played alone.
2. Player 1: press **F1** and choose **Host a session**.
3. Player 2: press **F1**, choose **Join a friend** and pick Player 1.
   To join by address instead, Player 1 turns that on in **Host controls**, and Player 2 chooses **Join by address**.

**In split screen**

Double-click **`3 - Split Screen.cmd`**. Player 1 is on top, with an Xbox controller or keyboard and mouse. Player 2 is
below, with a PlayStation controller, and joins by itself.

**Keys**

| Key | What it does |
|---|---|
| `F1` | Multiplayer menu: host, join, settings |
| `F6` | Player list: where everyone is, their health and level |
| `F7` (hold) | Teleport to a friend who is down |
| `E` on a friend | Trade |
| `H` | Hug, high five and gestures. Hold it on a hurt friend to use a Stimpak on them |
| `Y` | Text chat |

On a controller, hold **View** (or Share) and press the D-pad: **Up** opens the menu.

**Weather:** `F1` > Settings > Sharing > Weather now

## ⚙️ How it works

- **Two games, one world kept in step.** Each player runs their own copy of Fallout 4. The plugin tells the other game
  what happens: where each player is, the enemies, their health and deaths, loot, doors, quests and weather.
- **The host's game is the server.** There is nothing else to rent or run.
- **One game runs each enemy** at a time, and the other shows a copy that follows it. When a player opens a menu or
  walks away, the other game takes over, so enemies don't freeze.
- **Your saves are your own.** Co-op saves go in their own folder, apart from your single-player saves.

## 🧪 How it was tested

Version 2.3 passed about 6,600 automated tests and was played with two games at once on one PC. Two real PCs were last used
with 2.0. What nobody has tried yet is listed in [Testing](docs/coop/TESTING.md).

## 🗺️ Roadmap

- [x] Split screen on one PC
- [x] Joining through Steam
- [x] Your friend's real face and gear
- [x] Weather and starry nights
- [x] A dog for each player
- [x] Automatic updates
- [ ] Snow that stays on the ground
- [ ] A weather radar on the Pip-Boy

## 🐞 Reporting a problem

Open an [issue](https://github.com/skitzellez/coop-fallout/issues) and attach `F4Multiplayer.log` from
`Documents\My Games\Fallout4\F4SE\`. Say what you did just before it happened.

## 🙏 Credits

- **[F4Multiplayer](https://github.com/Jolley71717/F4Multiplayer)** by Jolley71717: the multiplayer mod this is
  built on (GPL-3.0-or-later).
- **[CommonLibF4](https://github.com/libxse/commonlibf4)**, **[F4SE](https://f4se.silverlock.org/)**, the
  **[Address Library](https://www.nexusmods.com/fallout4/mods/47327)** and **[ENet](http://enet.bespin.org)**.
- Co-op layer, weather, split screen, launchers and testing: **Skitzelles**.

## 📜 License

GPL-3.0-or-later with the Modding and Linking exceptions, the same as F4Multiplayer: see [LICENSE](LICENSE) and
[EXCEPTIONS](EXCEPTIONS). The source of version 2.3 is in the
[`coop-2.3`](https://github.com/skitzellez/coop-fallout/tree/coop-2.3) branch; how it differs from F4Multiplayer is in
[Changes](docs/coop/CHANGES.md).

Fallout and Fallout 4 are trademarks of Bethesda Softworks LLC, a ZeniMax Media company. COOP Fallout is a fan-made
mod and is not affiliated with or endorsed by Bethesda or ZeniMax.
