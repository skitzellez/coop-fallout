# Building COOP Fallout

Needs Visual Studio 2022 (Desktop development with C++), Git and [xmake](https://xmake.io) 3.0 or newer.

```bat
git clone --recurse-submodules https://github.com/skitzellez/coop-fallout
cd coop-fallout
xmake config -m releasedbg
xmake build F4Multiplayer
```

The plugin is written to `build\windows\x64\releasedbg\F4Multiplayer.dll`. Builds keep no folder names from the
PC they were made on (see the flags near the top of `xmake.lua`).

## The co-op tools
The scripts in `coop\tools` expect this layout (the one they were written in):

```
<any folder>\
  src\        this repository
  tools\      the contents of coop\tools
  config\     the contents of coop\config
  downloads\  f4se_0_07_09.7z and the Address Library zip for 1.11.240
  Play-Coop.cmd
```

- `tools\Install-Coop.ps1` installs the built plugin, F4SE and the Address Library into the game folder
  (`-Uninstall` removes exactly what it added).
- `Play-Coop.cmd` starts split-screen on one PC.
- `tools\Start-Lan.ps1 -Role Host` / `-Role Join -Address <host>` start network play.
- `tools\Make-SecondPcPackage.ps1` builds the player package (the release zip is that package without the two
  third-party downloads).
- `tools\Test-All.ps1` runs the automated suite on throw-away copies of the co-op saves; `Test-Soak60.ps1` the
  one-hour run. The developer channel they use (`tools\devctl.ps1`) listens on this PC only (127.0.0.1) and needs
  the token the plugin writes under `Documents\My Games\Fallout4\F4SE`.
