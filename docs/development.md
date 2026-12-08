# Development

## Setup

You need GNU make, a C compiler (GCC or Clang), SDL3, Python 3 for the
developer tools and tests (standard library only), and your own
copy of the game with `S2.EXE` (version 1.51, German or English; the sha256
values are in `config/`). Put the game anywhere; the repository never holds
game files. On Windows all of it comes from MSYS2 and the commands run in
its UCRT64 shell, see [porting.md](porting.md#windows-with-msys2); the
program is then `build/resettlered.exe`.

```
make GAME=/path/to/settlers2          # recompile and build build/resettlered
make run GAME=/path/to/settlers2
make soundfont                        # optional: a General MIDI SoundFont
```

The first `make` builds the recompiler, `build/recomp/recomp` from
`recomp/` and Capstone in `third_party/capstone`. `gen/files.mk` depends on
the recompiler, `config/*.json`, `S2.EXE` and the path of the game directory
(`gen/game.path`), so editing the recompiler or the config, or pointing
`GAME` elsewhere, regenerates `gen/` on the next `make`. `make clean`
removes `build/`, `make distclean` also `gen/` (with `BUILD=`/`GEN=` the
given directories).

For a game directory other than `orig/`, pass `GAME=` every time or export
it. Inside the repository, game directories named `orig*` are ignored by
git; `orig/` is the default. A binary holds one `S2.EXE` and refuses to
start with another (`check_game_exe` in `runtime/main.c`), so a second
version gets its own directories:

```
make -j GAME=orig-en GEN=gen/en BUILD=build/en
build/en/resettlered -g orig-en
```

`GAME` may contain spaces (`make GAME="/c/GOG Games/Settlers 2"`); `GEN`
and `BUILD` may not, since make's own targets live in them.

`make tcc` builds `build/resettlered-tcc`, the program for players
([launcher.md](launcher.md)). It needs no game directory to build: it
links the recompiler instead of game code, translates the `S2.EXE` of
`-g DIR` into `gen/` in the data folder when it starts and compiles that
with TinyCC, in under a second. With `build/gcc/` beside it
(`tools/gcc-bundle.sh build/gcc`) it builds the game module with gcc
after each translation instead, which takes 15 to 30 s and runs as fast
as `make`'s program ([launcher.md](launcher.md#the-gcc-module)). Headless it needs `--user-dir`, as there
is no data folder otherwise; `--gen DIR` compiles a `gen/` that make
wrote instead. Without `-g`, `--gen` and `--headless` it opens the
launcher window. `--install DIR` copies a game folder into `game/` in the
data folder without the window; headless without `-g` the program plays
that copy. The files the recompiler and TinyCC read are copied to
`build/tcc/`. It takes the same options and tests as `build/resettlered`:

```
make tcc
tools/gcc-bundle.sh build/gcc        # optional: gcc for the game module
build/resettlered-tcc -g orig --headless --nosound --user-dir /tmp/user \
    --shots /tmp/shots --script tests/scripts/free-game.txt
```

The launcher window runs test scripts too, with SDL's offscreen video
driver so no window opens: clicks are in design pixels of its 800x600
window, `choose PATH` answers the next file or folder dialog, `game ARGS`
gives the next game start more options (`runtime/launcher.c` lists the
steps). `tests/scripts/launcher.txt` goes through the first start with
`orig/` and the DS image and plays until `--quit-after`, which the window
hands to the game:

```
SDL_VIDEO_DRIVER=offscreen build/resettlered-tcc --user-dir /tmp/user \
    --shots /tmp/shots --script tests/scripts/launcher.txt --nosound --quit-after 14
```

Start it with `LANG=de_DE.UTF-8` for the German texts.

`make dist` packs the launcher program for the system it runs on
(`tools/package.sh`; on Linux it needs `patchelf` and `appimagetool`).
GitHub Actions does that for all three systems (`.github/workflows/build.yml`):
each push to `main` leaves the packages as artifacts of its run, and
pushing a tag makes a release with them:

```
git tag v0.1.0 && git push origin v0.1.0
```

The artifacts are the package files themselves, not zips, so `gh run
download` cannot unpack them; the run page offers them, or
`gh api repos/fthomys/ReSettlered II/actions/artifacts/ID/zip > FILE`.

Headless runs follow the real clock, and the game animates trees, water
and flags by its timer. A screenshot of a game scene therefore catches
whatever animation step the game reached by then, which depends on how
fast the code runs: the two programs, and even two TinyCC runs, give
different pictures there. Menu screenshots match pixel for pixel, apart
from the `+` the version label shows when the working tree had changes.

## Repository layout

| Path | Contents |
|---|---|
| `recomp/` | The recompiler in C, which the build runs and the launcher will carry |
| `tools/` | Developer tools in Python: `addrmap.py` (with `le.py`), `peek.py`, `logo.py`; `pngtoc.c` and `bin2c.c`, which the build compiles and runs for the window icon and the launcher window's fonts; `package.sh`, which packs the launcher program for players |
| `packaging/` | What the packages need besides the program: the Linux desktop file, the macOS `Info.plist`, the Windows icon resource and installer script, the players' README and the release notes |
| `.github/workflows/` | The CI: packages for every push to `main`, releases for tags |
| `runtime/` | The native runtime (C) |
| `config/` | One JSON file per supported executable |
| `patches/s2/` | Fixes and features for `S2.EXE`, written against `runtime/mod.h`; `<version>/addr.h` has the addresses for each version |
| `mods/` | The player's mods; `mods/README.md` is the guide |
| `maps/` | Maps that come with ReSettlered II, copied next to the program; `maps/README.md` |
| `examples/mods/` | Example mods |
| `tests/scripts/` | Input scripts for headless test runs |
| `third_party/` | SDL3 headers, TinySoundFont, Nuked OPL3, TinyCC, Capstone |
| `docs/` | This documentation |
| `gen/`, `build/`, `orig/` | Generated or local, ignored by git |

## Looking at the game

`gen/code_NNN.c` is the recompiled game, one function per guest function,
each instruction kept as a comment above its C code. Search it like a
disassembly:

```
grep -n "0049175d:" gen/code_*.c            # where an address lives
grep -n "call 0x490c75" gen/code_*.c         # callers
grep -n "0x60126c\]" gen/code_*.c            # uses of a global
awk '/^void f_00491732_orig\(void\)$/,/^}$/' gen/code_021.c | grep "/\*"   # one function, as assembly
```

`gen/analysis.log` lists the analysis decisions and warnings.
`tools/peek.py ADDRESS [LENGTH] [--str]` prints the image's bytes at a
guest address, as int16 rows or as strings. It reads the image as built,
before the game or a patch changed anything.

What is already known about the game is in [game-notes.md](game-notes.md).
Add to it whenever you find something.

## Running and debugging

| Option | Use |
|---|---|
| `-v`, `-v -v`, `-v -v -v` | info, debug, trace logging on stderr; `S2R_LOG=N` does the same. `resettlered.log` in the data folder always gets the info lines, more with `-v -v`; the start before stays in `resettlered-previous.log`. A fatal error also opens a message box, except headless |
| `--headless` | no window; with `--shots DIR` and `--script FILE` for tests |
| `--shots DIR` | where screenshots go (PrintScreen, script `shot`, `--shot-ms`) |
| `--shot-ms N` | headless: a screenshot every N ms |
| `--script FILE` | timed input, see below |
| `--quit-after S` | exit after S seconds |
| `--wav FILE` | record sound effects to FILE and music to FILE.music.wav |
| `--res WxH` | start in a resolution without changing the saved choice (up to 6144x3840) |
| `--ui-scale P` | override the UI scale percentage (100 to 300) |
| `--map-scale P` | override the map scale percentage (50 to 300), independent of UI scale |
| `--music auto\|fm\|gm\|ds\|off` | music synthesizer, or the DS music |
| `S2R_DESKTOP=WxH` | headless: pretend a screen size (the resolution menu lists scales of it) |
| `S2R_DISCORD_DIR=DIR` | look for Discord's socket only in DIR (on Windows a pipe name prefix such as `\\.\pipe\s2r-test-`); headless runs talk to Discord only with it |

A fatal error prints the guest registers and the guest call stack (exact,
from the shadow stack). `gdb -p $(pgrep resettlered)` shows host frames named
`f_XXXXXXXX_orig`, which are guest addresses.

### Input scripts

One action per line, times in seconds from the start, coordinates in game
pixels (the menus are 640x480):

```
3.0 mouse 320 240        move the pointer
3.5 click 320 240        left click; "click 320 240 r" for the right button
4.0 down 500 400 r       press and hold (r right, m middle, else left)
4.2 rel 20 0             move by 20, 0 as a captured right-drag does
4.5 up 560 400 r         release
5.0 key 1c               press and release a set-1 scancode (hex, 14b = left arrow)
5.5 wheel 2              mouse wheel, two steps away from the player
5.6 keydown 11           hold a key (W) ...
5.9 keyup 11             ... and let it go
5.8 resize 2560 1080     change simulated (headless) or window pixel size
5.9 uiclick 400 239      click the live overlay at design coordinates (800x600)
5.9 options              toggle the live in-game ReSettlered II options overlay
6.0 shot menu            save <shots>/menu.png
9.0 quit
```

`tests/scripts/free-game.txt` starts a free game and scrolls the map;
`tests/scripts/resolution-menu.txt` opens the resolution menu;
`tests/scripts/observation-window.txt` (with `--res 1360x768`, its clicks
need that size) zooms the map and checks that an observation window keeps
the game's own scale; `tests/scripts/ui-scale.txt` (with
`S2R_DESKTOP=2560x1440 --ui-scale 200 --map-scale 100`) checks independent
UI scale with high-resolution map compositing, map click translation, minimap
and wheel zoom; `tests/scripts/dynamic-res.txt` (with
`S2R_DESKTOP=1600x900 --ui-scale 150 --map-scale 100`) checks live mid-match
window resizing across 16:9, 21:9, 1:1 and 16:10 aspect ratios with camera
preservation and high-resolution map compositing;
`tests/scripts/ingame-options.txt` (windowed, with a scratch `--user-dir`)
opens Settlers II's in-game Options window, clicks the injected green
"ReSettlered II" button, tests live UI scale changes and tabs in the overlay,
and resumes gameplay; `tests/scripts/seafaring.txt` (also 1360x768, with
`-v`) switches seafaring on and starts a free game;
`tests/scripts/resettlered-maps.txt` (1360x768) starts a free game on the
first map of the "ReSettlered" section; `tests/scripts/ds-maps.txt`
(1360x768) does the same in "Siedler DS" and needs a `--user-dir` whose
`dsmaps/` `--ds-maps` filled from a cartridge image;
`tests/scripts/launcher.txt` drives the launcher window instead of the
game (see above); with `S2R_PHONE=2340x1080` (any width and height) the
launcher lays out as a phone of that size, to check the phone's pages on a
computer (the buttons only Android leaves out stay, and its clicks need the
phone's coordinates); its scripts know `click X Y`, `key NAME`,
`choose PATH`, `wheel X Y STEPS` and `shot NAME`;
`tests/scripts/right-grab.txt` right-drags with relative motion, as a
captured pointer sends it, and checks that the grabbed map follows
while the game's pointer stays put;
`tests/scripts/patches-page.txt` opens the ReSettlered II pages, switches
the keyboard camera off, seafaring on and its harbour sites off, then
shows Einstellungen and the key overview (use a scratch `--user-dir`, it
changes `settings.ini`);
`tests/scripts/activity-window.txt` (1360x768, scratch `--user-dir`)
opens the activity window and closes it over a building button: with
`pointer_stays` on, the game's pointer stays where the script put it,
with `pointer_stays=0` in `settings.ini` it jumps as in 1996;
`tests/scripts/discord.txt` switches the Discord status off and on, run
against `tests/discord-standin.py`, which stands in for Discord and logs
what it gets:

```
python3 tests/discord-standin.py /tmp/dc /tmp/dc.log 25 &
S2R_DISCORD_DIR=/tmp/dc build/resettlered -g $GAME --headless --nosound \
    --user-dir /tmp/user --script tests/scripts/discord.txt
```

On Windows Discord listens on named pipes, whose names cannot contain a
backslash, so there the stand-in and `S2R_DISCORD_DIR` take a prefix for
the pipe name instead of a folder:

```
PIPE='\\.\pipe\s2r-test-'
python3 tests/discord-standin.py "$PIPE" dc.log 25 &
S2R_DISCORD_DIR="$PIPE" build/resettlered.exe -g $GAME --headless --nosound \
    --user-dir user --script tests/scripts/discord.txt
```

Lines starting with `#` are comments.

```
build/resettlered -g $GAME --headless --nosound --shots /tmp/shots \
    --script tests/scripts/free-game.txt
```

Headless runs do not touch the player's data folder: without
`--user-dir` the game writes into the game directory as in DOS (the
resolution buttons write `SAVE\RES.DAT` and `S2R_RES.TXT`, every start
`DATA\REMAP.DAT`) and settings stay in memory. Run scripts that click
settings either on a copy of the game directory or with `--user-dir` set
to a scratch folder, which also tests the data folder itself.

### Temporary debug mods

The fastest way to watch a game function is a throwaway mod in
`mods/<name>/` that wraps it and prints registers or memory with
`mod_log`; `make` links it in, deleting the directory takes it out again.
See [mods/README.md](../mods/README.md).

```c
#include "mod.h"
MOD("probe", NULL);
MOD_REPLACE(00491732)
{
    mod_log("before: index %u", RB(0x618b20));
    MOD_ORIGINAL(00491732);
    mod_log("after: index %u", RB(0x618b20));
}
```

### Audio

`--wav out.wav` writes `out.wav` (effects) and `out.wav.music.wav`. Python's
`wave`/`array` modules are enough to check levels or pitch in a recording,
which is how the FM and General MIDI paths were compared.

## Before committing

1. `make` builds without warnings from `runtime/`, `patches/` and `mods/`
   (generated code is compiled with `-w`).
2. `tests/scripts/free-game.txt` reaches the map at 1024x768 and at a
   custom size (`--res 1920x1080`); look at the screenshots.
3. For changes to the map view (`zoom.c`, `camera.c`), also run
   `tests/scripts/observation-window.txt`.
4. For sound changes, record with `--wav` and check that both files have
   signal.
5. No game files, nothing from `gen/` or `build/`.

## Conventions

- C11 with GNU extensions (`-std=gnu11`), 4 spaces, Linux kernel brace
  style. Runtime code compiles with `-Wall -Wextra`.
- Comments say why, not what: DOS and x86 behaviour, why a heuristic
  exists, what a game structure means. No banner comments.
- Plain, factual prose in docs and comments. No em dashes.
- Game-specific addresses belong in `config/<version>.json` or
  `patches/s2/<version>/addr.h`, never in `runtime/` or in the patch
  code itself.
- Commit messages describe the change.

## Supporting another game version

The English (UK) and GOG builds of 1.51 were added this way. Builds of the game from the same
sources keep the code and differ in where things are, so the work is
finding addresses, not rewriting patches.

1. Map the addresses from the German build to the new one:

   ```
   python3 tools/addrmap.py orig/S2.EXE NEW/S2.EXE 0x4a9064 0x617865 ...
   python3 tools/addrmap.py orig/S2.EXE NEW/S2.EXE \
       --header patches/s2/v151_de/addr.h > patches/s2/NEW/addr.h
   ```

   `addrmap.py` pairs the relocation records of both files. Data maps
   through the instructions that use it, code through how far each stretch
   of code moved; every result is checked against the bytes at both
   places. A value marked `CHECK` needs a look by hand: compare the code
   that uses it in both builds (the generated C in each build's `gen/`
   shows every instruction with its address). In the English build that was the language word, see
   [game-notes.md](game-notes.md#the-english-build).
2. Copy `config/s2_v151.json`, set `sha256`, replace the addresses in
   `extra_entries`, `extra_entry_ranges`, `mouse_xy`, `runtime_imm` and
   `relocate` with the mapped ones, and point `patch_addresses` at the new
   table.
3. Build in separate directories (`GEN=gen/x BUILD=build/x`) and run the
   test scripts with screenshots. Menus may be laid out differently in
   another language (the English main menu has a title text and no date
   line), so look at every page the patches touch.

For a build from other sources (another patch level), `addrmap.py` will
mark much more as `CHECK`. Then the functions have to be found by their
instruction patterns (see [game-notes.md](game-notes.md)), and a patch
whose function changed may need its own code for that version.
