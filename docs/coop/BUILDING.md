# Building COOP Fallout

Needs Visual Studio 2022 (Desktop development with C++), Git and [xmake](https://xmake.io) 3.0 or newer.

```bat
git clone --recurse-submodules -b coop-2.1 https://github.com/skitzellez/coop-fallout
cd coop-fallout
xmake config -m releasedbg
xmake build -y
```

The plugin is written to `build\windows\x64\releasedbg\F4Multiplayer.dll`.

- `build\windows\x64\releasedbg\F4MPTests.exe` runs the automated tests.
- `coop\Make-Package.ps1 -Out <new folder>` makes the folder players install from.
