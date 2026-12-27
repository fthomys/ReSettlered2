<p align="center">
  <img src="assets/logo.png" alt="ReSettlered II logo: a gold blackletter R with a Roman II" width="180">
</p>

<h1 align="center">ReSettlered II</h1>

<p align="center">
  <b><em>The Settlers II Gold Edition</em> (<em>Die Siedler II Gold Edition</em>, DOS, 1997) for Windows, Linux, macOS and Android.
  The game's own code is translated to C and runs without DOSBox or an emulator.</b>
</p>

<p align="center">
  <a href="https://github.com/fthomys/ReSettlered2/releases/latest"><img alt="Latest release" src="https://img.shields.io/github/v/release/fthomys/ReSettlered2?label=latest&labelColor=341804&color=FBC433"></a>
  <a href="https://github.com/fthomys/ReSettlered2/releases/latest"><img alt="Downloads of the latest release" src="https://img.shields.io/github/downloads/fthomys/ReSettlered2/latest/total?label=latest%20downloads&labelColor=341804&color=FBC433"></a>
  <a href="https://github.com/fthomys/ReSettlered2/releases"><img alt="All downloads" src="https://img.shields.io/github/downloads/fthomys/ReSettlered2/total?label=all%20downloads&labelColor=341804&color=FBC433"></a>
  <a href="https://github.com/fthomys/ReSettlered2/releases/tag/nightly"><img alt="Date of the nightly build" src="https://img.shields.io/github/release-date-pre/fthomys/ReSettlered2?label=nightly&labelColor=341804&color=FBC433"></a>
  <br>
  <img alt="Platform: Windows 10 and 11" src="https://img.shields.io/badge/platform-Windows%2010%2F11-FBC433?labelColor=341804">
  <img alt="Platform: Linux AppImage" src="https://img.shields.io/badge/platform-Linux%20AppImage-FBC433?labelColor=341804&logo=linux&logoColor=white">
  <img alt="Platform: macOS on Apple Silicon" src="https://img.shields.io/badge/platform-macOS%20arm64-FBC433?labelColor=341804&logo=apple&logoColor=white">
  <img alt="Platform: Android arm64, early test" src="https://img.shields.io/badge/platform-Android%20arm64%2C%20early%20test-FBC433?labelColor=341804&logo=android&logoColor=white">
  <br>
  <a href="https://github.com/fthomys/ReSettlered2/commits/main"><img alt="Last commit" src="https://img.shields.io/github/last-commit/fthomys/ReSettlered2?label=last%20commit&labelColor=341804&color=FBC433"></a>
  <a href="https://github.com/fthomys/ReSettlered2/issues"><img alt="Open issues" src="https://img.shields.io/github/issues/fthomys/ReSettlered2?label=open%20issues&labelColor=341804&color=FBC433"></a>
  <a href="LICENSE"><img alt="License: GPL-3.0-or-later" src="https://img.shields.io/badge/license-GPL--3.0--or--later-FBC433?labelColor=341804"></a>
</p>

<p align="center">
  <a href="https://github.com/fthomys/ReSettlered2/releases/latest"><img alt="Download the latest release for Windows" src="https://img.shields.io/badge/%E2%AC%87%20download-latest%20for%20Windows-FBC433?style=for-the-badge&labelColor=341804"></a>
  <a href="https://github.com/fthomys/ReSettlered2/releases/latest"><img alt="Download the latest release for Linux" src="https://img.shields.io/badge/%E2%AC%87%20download-latest%20for%20Linux%20%28AppImage%29-FBC433?style=for-the-badge&labelColor=341804"></a>
  <br>
  <a href="https://github.com/fthomys/ReSettlered2/releases/latest"><img alt="Download the latest release for macOS" src="https://img.shields.io/badge/%E2%AC%87%20download-latest%20for%20macOS%20%28DMG%29-FBC433?style=for-the-badge&labelColor=341804"></a>
  <a href="https://github.com/fthomys/ReSettlered2/releases/latest"><img alt="Download the latest release for Android" src="https://img.shields.io/badge/%E2%AC%87%20download-latest%20for%20Android%20%28APK%29-FBC433?style=for-the-badge&labelColor=341804"></a>
</p>

<p align="center">
  <a href="https://recomplauncher.com/game/resettlered2"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>
</p>

<p align="center">
  <a href="https://discord.gg/8hA4rgVzBG"><img alt="Join our Discord server" src="https://img.shields.io/badge/Join%20our%20Discord-5865F2?style=for-the-badge&logo=discord&logoColor=white" height="48"></a>
</p>

<p align="center">
  <b><a href="https://github.com/fthomys/ReSettlered2/releases">Releases</a></b> ·
  <a href="CHANGELOG.md">Changelog</a> ·
  <a href="docs/patches.md">Patches</a> ·
  <a href="docs/README.md">Docs</a> ·
  <a href="CONTRIBUTING.md">Contributing</a> ·
  <a href="CREDITS.md">Credits</a> ·
  <a href="PRIVACY.md">Privacy</a> ·
  <a href="LEGAL.md">Legal</a> ·
  <a href="https://discord.gg/8hA4rgVzBG">Discord</a> ·
  <a href="https://github.com/fthomys/ReSettlered2/issues">Issues</a>
</p>

> [!IMPORTANT]
> **No game files are included.** You need your own copy of *The Settlers
> II Gold Edition* 1.51 from GOG: the German, French, Polish or English
> (US) edition. Only the GOG editions are supported and tested. The packages
> hold only the launcher; it copies the game from your folder and
> translates `S2.EXE` on your machine.

## Features

### Screen
- The game fills the window at any size up to 6144×3840, 21:9 and 32:9
  included, also when you resize the window during a game.
- Menus and windows can have a different scale than the map.
- The mouse wheel zooms the map from 100% to 600% around the pointer.
- The game draws at the display's refresh rate, and the map scrolls by
  fractions of a pixel.
- Alt+Enter switches between a window and borderless fullscreen.

### Patches
- Each change to the game is a switch; with it off, that part plays as in
  1996. The list is in [docs/patches.md](docs/patches.md).
- On by default: scrolling with the arrow keys or W, A, S, D, dragging the
  map with the middle or right button, the wheel zoom, and game speed up
  to 4x with V.
- Off by default, with a question before they switch on: seafaring in
  free games with generated harbour sites, and fixes for the ship
  transport.
- Cheats open every chapter of the Roman campaign or every land of the
  world campaign; the saved progress stays as it is.
- The switches are on the ReSettlered II page of the main menu, in a game
  under Alt+O, and in the launcher.

### Music
- FM music from the game's own sound drivers, recompiled and played
  through a model of the OPL3 chip.
- General MIDI with a SoundFont. The launcher downloads GeneralUser GS or
  takes a `.sf2` file of yours.
- The two music pieces of Die Siedler DS, taken from your own cartridge
  image.

### Maps
- Korobo, a map for 7 players with harbour sites, made for this project.
  The map chooser lists it under "ReSettlered".
- 106 maps of Die Siedler DS, taken from your own cartridge image and
  listed under "Siedler DS".

### Launcher
- You choose the game folder once. The launcher checks the version,
  copies the game and translates `S2.EXE`; on Windows, Linux and Android a
  bundled compiler then builds the faster version, once per version.
- It looks for a new release on GitHub at every start. Settings switches
  it to the nightly or turns the check off.
- It speaks German, English or Italian: your system's language, or the
  one you choose in the language window. ReSettlered II's pages in the
  game follow it. The game's own texts are German or English, as your
  copy has them.

### Discord
- While Discord runs, your status shows the main menu, or the kind of game
  with its map and the time played. The switch is on the game's
  ReSettlered II page, under Settings.

### Android (early test)
- The launcher runs as an app and translates the game on the device. A
  tap is a left click and holding still a right click; one finger
  scrolls, two fingers zoom. Tested on a Galaxy S26 Ultra, a Galaxy Tab
  S11 and the emulator ([docs/android.md](docs/android.md)).

Not there yet: the intro video (no player for its format) and the map
editor. Everything open is in the [roadmap](docs/roadmap.md).

## Quick start

### RecompLauncher
In [RecompLauncher](https://recomplauncher.com/game/resettlered2), install
ReSettlered II, choose your game folder in **Easy Setup** and press
**Play**. The settings, the patches and the backups of your saved games are
on the game's page there, and RecompLauncher installs the updates.

### Windows
1. Download `ReSettlered2-<version>-windows-x86_64-setup.exe` from the
   [latest release](https://github.com/fthomys/ReSettlered2/releases/latest)
   and run it. If SmartScreen warns, choose **More info**, then **Run
   anyway**.
2. Start ReSettlered II and choose the folder Die Siedler II is installed
   in. The first time it copies and builds the game, which takes about
   half a minute.
3. Press **Play**.

The `.zip` of the same release runs from any folder, but does not update
itself. It can also [keep everything beside the program](#portable-mode).

### macOS (Apple Silicon)
1. Download `ReSettlered2-<version>-macos-arm64.dmg`, open it and drag
   ReSettlered II into Applications.
2. Open it. macOS refuses the unsigned app the first time: allow it under
   System Settings, Privacy & Security, **Open Anyway**.
3. Choose your game folder, then press **Play**.

The launcher and the game run on Apple Silicon. A DMG for Intel Macs is
in the [nightly](https://github.com/fthomys/ReSettlered2/releases/tag/nightly)
only, as it has not been tried on an Intel Mac yet.

### Linux
1. Download `ReSettlered2-<version>-linux-x86_64.AppImage`, make it
   executable (`chmod +x`) and start it.
2. Choose your game folder, then press **Play**.

The `.tar.gz` unpacks anywhere and starts with `resettlered2`; it does
not update itself.

### Android (early test)
1. Install `ReSettlered2-<version>-android-arm64.apk`.
2. Choose the [data folder](docs/android.md#data-folder) for your saved
   games, settings and log. **Use this folder** takes
   `Documents/ReSettlered2`; Android then asks once for access to all files.
3. Copy your game folder onto the phone, into a folder of its own such as
   `Download/S2GOLD`.
4. Choose that folder in the app, then press **Play**.

### Maps and music of Die Siedler DS
In the launcher, open **Maps**, then **Maps from Settlers DS…**, and
choose your cartridge image (`.nds`).
Only the European cartridge (AUZP) has been tried.

## Common problems

- If there is no music, General MIDI is missing its SoundFont: in the
  launcher, **Settings**, **SoundFont**, **Download**. Or set the music to
  FM.
- If the launcher refuses the game folder, it is not one of GOG's German,
  French, Polish or English (US) editions, or its `S2.EXE` was changed.
  Copies from other sources are not supported.
- If the launcher says that files are missing, the folder was not copied
  completely, for example onto the phone. Copy it again and choose it
  under **Tools**, **Change game folder…**.
- "Intro" in the main menu ends the game, since there is no video player
  yet. The launcher starts the game again.
- Android's folder picker does not take the top of the storage or
  `Download` itself. Put the game into a folder of its own.

If it is none of these, see [Reporting problems](#reporting-problems).

## Where your saves, logs and settings are

Everything ReSettlered II writes goes into its data folder. Your game
folder is only read.

| System | Data folder |
|---|---|
| Windows | `%APPDATA%\ReSettlered2\` |
| macOS | `~/Library/Application Support/ReSettlered2/` |
| Linux | `~/.local/share/ReSettlered2/` |
| Android | the folder chosen at the first start, `Documents/ReSettlered2` by default ([Android](docs/android.md#data-folder)) |
| RecompLauncher | `recompdata/` in the folder it installed ReSettlered II in |

| What | Where in it |
|---|---|
| Saved games and campaign progress | `s2_v151/SAVE/` (German), `s2_v151_en/SAVE/`, `s2_v151_gog/SAVE/` |
| Settings | `settings.ini` |
| Log | `resettlered.log`; the start before is in `resettlered-previous.log` |
| SoundFont | `soundfonts/` |
| Maps and music of Die Siedler DS | `dsmaps/`, `dsmusic/` |
| The launcher's copy of the game and its translation | `game/`, `gen/` (on Android inside the app) |

On the first start the saved games and the campaign progress are copied
from your game folder's `SAVE`. A data folder called `ReSettlered`, from
before the project's rename, moves here by itself.

RecompLauncher starts with a data folder of its own. To bring your saved
games along, copy the `s2_v151…` folders from your data folder into
`recompdata/` (**Open Data Folder** on the game's page).

### Portable mode

For a USB stick, or to keep everything in one place (Windows zip and Linux
`.tar.gz`):

1. Unpack the archive into a folder you may write to, so not
   `C:\Program Files`.
2. Make a folder named `portable` beside `ReSettlered2.exe` (Linux:
   `resettlered2`).
3. Start ReSettlered II.

The `portable` folder now takes the data folder's place, and screenshots go
into `portable/screenshots/`. To bring your saved games and settings along,
copy what is in your data folder into `portable` before you start. To update,
unpack the new archive over the old folder.

## Reporting problems

[Open an issue](https://github.com/fthomys/ReSettlered2/issues/new) with
`resettlered.log` from the start where it happened (**Tools**, **Open the
log** in the launcher; on Android in the data folder), your system and
your version of the game. Never
attach game files or the `game/` and `gen/` folders.

You can also report a problem on the
[Discord server](https://discord.gg/8hA4rgVzBG), with the same log, and
ask questions or talk about ReSettlered II there.

## For developers

```
make -j GAME=/path/to/settlers2      # build/resettlered, with the game's code linked in
make run GAME=/path/to/settlers2
make tcc                             # build/resettlered-tcc, the launcher program of the packages
```

Building on each system, the command line options, tests and debugging:
[docs/development.md](docs/development.md). How it works:
[docs/architecture.md](docs/architecture.md). Mods in C:
[mods/README.md](mods/README.md). The rules for changes:
[CONTRIBUTING.md](CONTRIBUTING.md). All pages: [docs/](docs/README.md).

## License

GPL-3.0-or-later, see [LICENSE](LICENSE). Third-party code keeps its own
license, see [CREDITS.md](CREDITS.md). The game is not part of this
project: what stays under its copyright and must never be shared is in
[LEGAL.md](LEGAL.md).

## AI disclosure

Most of this project was written by AI. Claude (Anthropic), working in
Claude Code, wrote the bulk of the recompiler, the runtime, the patches and
the documentation. The maintainer set the goals, tested the game and
decided what went in. `CLAUDE.md` and `.claude/memory/` are the notes
Claude works from in this repository.
