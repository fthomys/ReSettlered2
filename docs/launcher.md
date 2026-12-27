# Launcher

Players get one program per system and no build tools. It holds no code of
the game: it copies the player's game, translates their `S2.EXE` on their
machine and starts it. `make tcc` builds it as `build/resettlered-tcc`.

| In the package (our code) | Made on the player's machine |
|---|---|
| Runtime, recompiler (C), libtcc, launcher window | `gen/`, the translated `S2.EXE` |
| Patches, configs, headers (addresses, no game bytes) | the game module gcc or clang builds from it |
| gcc and binutils (Windows, Linux), clang and lld (Android) | the copy of the game in the data folder (on Android in the app's own storage) |
| | maps and music taken from a Die Siedler DS cartridge |

Nothing made from the game is distributed. The CI builds the packages
without game files, so nothing can get in.

## First start

1. The player chooses the folder Die Siedler II is installed in. The
   sha256 of `S2.EXE` picks the config; any other or changed file is
   refused with a message that names the supported GOG editions
   ([development.md](development.md#supporting-another-game-version)).
2. Two ticks switch whole patch groups: comfort patches (on) and game
   patches (off). Each patch can be changed later.
3. The game is copied into `game/` in the data folder (`runtime/install.c`;
   on Android in the app's own storage, [android.md](android.md#data-folder)):
   `S2.EXE`, `SETUP.INI`, `DATA`, `GFX`, `DRIVERS`, `SAVE`, `WORLDS` and
   GOG's `__support/save`, about 40 MB. The copy goes into `game.new/` and
   replaces `game/` only when it holds every file the game opens in all
   editions (`game_files`); otherwise the window names what is missing.
   **Play** and **Check the game copy** look for the same files.
4. Optionally the maps and music of a Die Siedler DS cartridge image.
5. `S2.EXE` is translated into `gen/` and the game module is built (see
   [Compiling](#compiling-the-game)).

`--install DIR` does steps 1 and 3 without the window, `--prepare` 1 and 3
to 5 ([RecompLauncher](#recomplauncher)).

A map the player added to the old copy's `WORLDS` moves into the new one,
unless that brings a map of the same name.

## RecompLauncher

[RecompLauncher](https://recomplauncher.com) reads
[`recomplauncher.json`](../recomplauncher.json) from the top of a package
and then sets the game up, shows the settings and backs up the saved games
itself. Its [guide](https://github.com/elripalda/RecompLauncher/blob/main/docs/DEVELOPERS.md)
describes the file. Every package but the DMG and the APKs carries it; the
macOS zip exists for it, since RecompLauncher takes the app from a zip.

| Part | What it does here |
|---|---|
| Setup | `--prepare --game=DIR [--ds-maps=FILE] [--soundfont=FILE] [--get-soundfont]` (`runtime/recomplauncher.c`): copies, translates and builds the module without a window, and prints `progress` and `wrong-input` lines. It runs again after every release, without `--game` when the player's folder is gone, and does only what is due. |
| Play | `--play` starts the copy without the launcher window |
| Settings | written into `settings.ini` before a start: all patches and the settings of the game's own page |
| Saved games | the `SAVE` folder of each version; on Android the same folders in `Documents/ReSettlered2`, so phone and computer share them |
| Buttons | open the folders for own maps, screenshots and the data |

Three variables come from RecompLauncher:

| Variable | Effect |
|---|---|
| `RECOMPLAUNCHER_DATA` | the data folder (`recompdata/` in the game's folder). It goes before `portable/` but after `--user-dir`; screenshots go into its `screenshots/`. |
| `RECOMPLAUNCHER=1` | no update check, and the launcher window has no buttons for updates (`update_managed`). On Android it comes as an extra of the intent. |
| `RECOMPLAUNCHER_MODE=bigpicture` | the game starts fullscreen |

- `--play` keeps the launcher's process around the game, since `S2.EXE` ends
  with code 1 after a plain quit too: it exits with 0 then and with 1 after
  an error, starts the game again after "Intro", and opens the window only
  for an error or a translation that is due.
- RecompLauncher cannot ask before a game patch goes on, so the help texts
  of those patches carry the warning. The file's texts are English only, as
  the format has no translations.
- `tools/check_manifest.py` runs with `make tcc` and stops the build when a
  patch of `runtime/patchlist.h` or a version's save folder differs from
  the file.

## Pages

The window is 800x600 design pixels, scaled to the display, in one of
the [languages](#languages).

| Page | What it holds |
|---|---|
| Main | the game's main menu picture (`GFX/PICS/SETUP010.LBM` of the copy) with Play, Maps, Settings, Tools, Patches and Quit where the game has its buttons; the version lines; bottom right, Join Discord (the project's server) above GitHub (the project's page) above the other ReSettlered projects (`projects[]` in `launcher.c`) |
| Maps | the DS maps; importing a `.swd` or `.wld` into the copy's `WORLDS` (the map chooser's section for the player's own maps), checked and given a DOS name; opening that folder |
| Settings | fullscreen, scaling, music, the SoundFont, the frame rate overlay, language, the log level (normal, detailed, everything: `-v` for the game), the update channel |
| Tools | another game folder, translating again, checking the copy, opening the saved games, the data folder and the log, looking for updates; on Android the data folder's name and **Change data folder…** in place of the buttons that open folders |
| Patches | the same list as the game's ([patches.md](patches.md)), scrolling with the wheel, a scroll bar or a finger |

The pages below the main page use the options picture (`SETUP013.LBM`).
Tab moves a focus ring, Enter plays or confirms, Escape goes back. An error
opens a window with OK and "Open the log".

The look comes from `runtime/ui.c`: buttons with mottled faces and stone
edges made from noise in the game's colours, framed windows, text in
Alegreya Sans and titles in UnifrakturCook with the II in Cinzel. Nothing
is taken from the game but the pictures of the player's copy. One click
presses one button only (`click_taken`), so a window it opens does not
take the same click.

On a phone (`ui_compact`) the design is 400 pixels high and as wide as the
screen, buttons are 46 high (about 9 mm), the pages have two columns, and
fullscreen and the buttons that open folders are left out
([android.md](android.md)). A screen squarer than 16:9, a tablet's, keeps
711 pixels of width and gets more height. No layout is drawn at more than 4
screen pixels per design pixel, past which the fonts do not fit their
texture.

### SoundFont

Settings, SoundFont opens a window: **Download** fetches GeneralUser GS
2.0.3 (31 MB) from this project's release
`soundfont-generaluser-gs-2.0.3`, checks its sha256 and keeps its
`LICENSE.txt` beside it; **Choose file** takes a `.sf2` (checked for the
RIFF form `sfbk`); **Read license** opens it on the author's GitHub. The
new file replaces the old one in `soundfonts/` only when complete
(`runtime/soundfont.c`). The release is a pre-release that is never
"latest", so the update check does not see it.

## Languages

| Language | Code | Launcher | Overlay | Patches' pages |
|---|---|---|---|---|
| English | `en` | `runtime/launcher_en.c` | `ov_en` in `runtime/overlay.c` | `patches/s2/lang_en.c` |
| German | `de` | `runtime/launcher_de.c` | `ov_de` | `patches/s2/lang_de.c` |
| Italian | `it` | `runtime/launcher_it.c` | `ov_it` | `patches/s2/lang_it.c` |

`runtime/language.c` picks one language for all three:

1. the choice of the language window, kept in `launcher_language` as the
   code;
2. else the first of the system's preferred languages in the table;
3. else the game's own, German or English. A headless run skips step 2,
   so its screenshots are the same on every machine.

The game's own texts stay in the language of the copy
([patches.md](patches.md#keys)). A text a table lacks is shown in English.

A new language takes these steps:

1. Add it to the enum and to `languages[]` (`runtime/rt.h`,
   `runtime/language.c`): code, own name, date format.
2. Copy the three English tables, translate them, and add each to the
   `tables[]` of `tr()` (`launcher.c`), `tr_ov()` (`overlay.c`) and
   `lang()` (`patches/s2/lang.c`).
3. Add its row to the table above.

`tools/check_texts.py` runs with `make`. It stops the build when a text
takes other printf arguments than the English one, or when English does
not have it. A text one language lacks and another words differently is
listed as missing. The patches' pages use the game's fonts, code page 437:
a language needs its letters there (`menu_set_string`).

## The game as a process

Play starts the program again with `-g <data>/game --gen <data>/gen
--launched` and the window's options, after translating if
`gen/source.txt` is out of date. The window hides, reads what the game
prints and comes back when it ends. It then shows the runtime's fatal
error, the game's own "CRITICAL ERROR" or "OUTER MAIN LOOP ERROR" line, or
the exit code. After a heap error it copies the game's `HEAP.LOG` into
the log. On exit code 2 ("Intro") and 3 it starts the game again at once,
as `SIEDLER2.EXE` did around its videos.

The translation also runs as a process of its own (`--translate GAME_DIR
OUT_DIR`), since the recompiler never frees its memory (about 150 MB) and
a crash in the analysis then ends only that process. All processes append
to the same `resettlered.log`.

`gen/source.txt` names the program's revision and the `S2.EXE`'s sha256;
while both match, the next start skips the translation (1.3 to 1.7 s). A
build from uncommitted changes carries the program file's time in that
stamp, so it translates once after each build.

On Android there is no second process: the translation runs on a thread and
Play runs the game in the same process ([android.md](android.md)).

## Compiling the game

| System | Compiler | Time | Speed |
|---|---|---|---|
| Windows, Linux | the bundled gcc, `-O2`, into `gen/gcc/game.dll` or `game.so` | 15 s on 12 threads, about 25 s on 4, once per translation | as fast as a build with make |
| Android | the bundled clang and lld (Termux), `-O2`, into `game.so` | longer, on up to 4 cores | |
| macOS, and wherever the above fails | TinyCC (libtcc), in memory at every start | 0.2 to 0.6 s | half of clang `-O2` on an M4; far slower on Windows |

TinyCC was measured on a free game at 1920x1080 (Apple M4): 3.4 ms of work
per frame against clang's 1.8 ms. On Windows (Ryzen 7 5800X3D, 2048x1152)
the gap was far larger, 28 to 54 ms against gcc's 1.8, which is why gcc
builds the module there. `gen/gcc/built.txt` or `failed.txt` hold
`gen/source.txt`'s text: a module from other code is not loaded, and a
failed build is not tried again until the next translation. The game then
runs on TinyCC and the launcher says so once.

- TinyCC sees only headers that come with the program
  (`runtime/tcclibc/`, its own `include/`). Runtime and C library
  functions reach the game code through `tcc_add_symbol` (`exports` in
  `module_tcc.c`). It does not inline `static inline` functions, and its
  ARM64 assembler has no `.incbin`, so the module reads `image.bin` from
  the file.
- Windows and TinyCC: the game code takes the runtime's functions and
  variables like a program from a DLL. Variables need
  `__declspec(dllimport)` (`RT_DATA` in `runtime/cpu.h`) in every
  declaration, the recompiler's too. A missing one links without a word
  and reads the import entry's address instead of the value.
- The gcc module takes all of `gen/` and the version's patches, largest
  file first, on three quarters of the cores. On Windows the program
  writes `gen/gcc/imports.c` with a pointer `__imp_NAME` per export and a
  table it fills after loading (`gcc_open`), since `ucrtbase.dll` lacks
  `snprintf` and `fprintf` under those names; the file also runs the
  constructors and brings `___chkstk_ms`. On Linux the module takes the
  runtime from the program's dynamic symbols (`-rdynamic`) and links with
  `-Bsymbolic`. gcc starts without console windows (`host_run_hidden`).
- `tools/gcc-bundle.sh OUT` copies the build system's gcc with what it
  loads (53 MB from MSYS2 UCRT64), `tools/gcc-licenses.sh` records the
  licence notices and sources, and `tools/package.sh` puts both into the
  Windows and Linux packages and builds a small module as a check.

## Packages and CI

`.github/workflows/build.yml` builds `make tcc` on Ubuntu 22.04, macOS 15
(Apple Silicon, and Intel on `macos-15-intel`), Windows (MSYS2 UCRT64) and
Android, and packs it with `tools/package.sh` (`make dist` does the same
locally). Every push to `main` replaces the pre-release `nightly`; a tag
`v*` makes a release and posts it in `#rs2-releases` on Discord, through
the webhook in the secret `DISCORD_RELEASES`. A tag with a hyphen
(`v0.2.0-rc1`) makes a pre-release, which is not posted.

`tools/release-notes.sh` writes a release's notes: the version's section
of `CHANGELOG.md`, then `packaging/release-notes.md`, then GitHub's new
contributors and its link to the commits. A tag whose version has no
section stops the run before the builds; a pre-release needs none.
`tools/release-notes.sh v1.2.8` prints the notes before you tag, and every
run shows the newest section's notes on its page. The notes end with a
hidden line naming the commit and its time, which the updates read.

| System | Package |
|---|---|
| Windows | `ReSettlered2.exe` with `SDL3.dll` and the other MSYS2 DLLs it imports, as a zip and as an Inno Setup installer (`packaging/windows/installer.iss`, Inno Setup 6.7 or newer). It installs for the current user without asking (`/ALLUSERS` for everyone), speaks German or English after the Windows language, adds a Start menu entry and optionally a desktop icon, installs over a ReSettlered from before the rename, and asks on uninstall whether to delete the data folder. |
| macOS | `ReSettlered2.app` in a DMG, and in a zip for [RecompLauncher](#recomplauncher); `tcc/` and `maps/` in `Contents/Resources/`, SDL3 (for macOS 11) in `Contents/Frameworks/`, signed ad hoc. The Intel packages go into the nightly only. |
| Linux | an AppImage (glibc 2.35 or newer, SDL3 built on the oldest runner) and a tar.gz with the same program in `ReSettlered2/` |
| Android | APKs for arm64 and x86_64, and a universal one for older updaters ([android.md](android.md)) |

Every package carries the licenses of ReSettlered II and of what is built
into it (`licenses/`) and a README for players (`packaging/README.txt`).
The CI turns `core.autocrlf` off: a CRLF checkout looked changed to MSYS2's
git, gave the program a `+` revision and made it translate at every start.

## Updates

`runtime/update.c`. The channel is a setting: stable (the default),
nightly or off. The installed program (the Windows installer's, the
AppImage, the macOS app, the APK) asks the GitHub API for the channel's
release at every start, and Tools has "Check for updates". Started by
[RecompLauncher](#recomplauncher) it does neither. A release whose
hidden line names another commit made later than this build's is newer;
the main page then offers it.

- The system's `curl` fetches (Windows 10 and 11 and macOS ship it), so
  the program has no TLS code. HTTPS only, redirects included; a transfer
  under 1 KB/s for 30 seconds gives up. Android fetches through Java.
- The download is installed only when its sha256 matches the `digest`
  GitHub lists for the asset. That catches a file changed on the way, not
  a release made with the GitHub account itself.
- Windows runs the installer with `/SILENT /RELAUNCH=1` and starts the
  program again with the rights of the user who clicked Update. Linux
  renames the new AppImage over the old one. macOS mounts the DMG, copies
  the app next to the old one with `ditto` and swaps them. Android opens the
  APK in the browser.
- Going back is allowed. `settings.ini` keeps `last_build`, and a build
  older than the last one says so once at start.
- Tests point the launcher at a stand-in folder with `S2R_UPDATE_URL`
  (`file://` URLs).

## Decisions

- One program per system that the player points at their game; players
  never need a command line. The model was Unleashed Recompiled's first
  start, with the DS cartridge in the place of its DLC.
- TinyCC in the program, since it compiles all of `gen/` in under a
  second; gcc or clang builds the fast module where the package can bring
  one.
- All of `gen/` goes to gcc, not a list of hot functions as in ReSettlered
  IV: Siedler II's code is small enough.
- Zig was weighed against gcc: one compiler for macOS too,
  but several hundred MB against 53 MB.
- The recompiler is C with Capstone linked in, so neither the build nor
  the player needs Python.
- The window is our own C on SDL3, no C++ and no UI library. On Windows it
  draws with SDL's software renderer: with a Direct3D swap chain, G-Sync's
  windowed mode ran the whole screen at the launcher's frame rate.
- No music in the launcher.
- The packages are unsigned: no Apple developer account and no Windows
  signing certificate.
