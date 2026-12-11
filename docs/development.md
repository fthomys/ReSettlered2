# Development

The rules for changes are in [CONTRIBUTING.md](../CONTRIBUTING.md).

## Setup

You need GNU make, gcc or clang, SDL3, Python 3 for the build's text check,
the developer tools and tests (standard library only), and your own copy of
the game. On Windows
all of it comes from MSYS2 ([porting.md](porting.md#windows-with-msys2)),
on macOS from Homebrew ([porting.md](porting.md#macos)).

```
make -j GAME=/path/to/settlers2        # recompile when needed, build build/resettlered
make run GAME=/path/to/settlers2
make soundfont                         # optional: GeneralUser GS for General MIDI
make tcc                               # build/resettlered-tcc, the launcher program
tools/gcc-bundle.sh build/gcc          # optional: gcc beside it, for the game module
make dist                              # the package for this system (tools/package.sh)
```

The first `make` builds the recompiler (`build/recomp/recomp`, from
`recomp/` and Capstone). `gen/` is written again when the recompiler, a
config, `S2.EXE` or the path of `GAME` changes. `make clean` removes
`build/`, `make distclean` also `gen/`.

Game folders named `orig*` inside the checkout are ignored by git; `orig/`
is the default `GAME`. A program holds the code of one `S2.EXE` and
refuses another (`check_game_exe`), so a second version gets its own
folders:

```
make -j GAME=orig-en GEN=gen/en BUILD=build/en
build/en/resettlered -g orig-en
```

`GAME` may contain spaces; `GEN` and `BUILD` may not.

`build/resettlered-tcc` takes the same options and test scripts. Headless
it needs `--user-dir`, since it has no data folder otherwise; `--gen DIR`
compiles a `gen/` that make wrote. Without `-g`, `--gen` and
`--headless` it opens the launcher window.

Releases come from the CI: every push to `main` replaces the nightly, a
tag makes a release ([launcher.md](launcher.md#packages-and-ci)). Its
artifacts are the package files themselves, so `gh run download` cannot
unpack them; take them from the run page or with
`gh api repos/fthomys/ReSettlered2/actions/artifacts/ID/zip > FILE`.

## Repository layout

| Path | Contents |
|---|---|
| `recomp/` | The recompiler in C |
| `runtime/` | The native runtime ([architecture.md](architecture.md#the-runtime-runtime)) |
| `config/` | One JSON file per supported executable |
| `patches/s2/` | Fixes and features for `S2.EXE`; `<version>/addr.h` has each version's addresses |
| `mods/`, `examples/mods/` | Mods ([mods/README.md](../mods/README.md)) |
| `maps/` | Maps that come with ReSettlered II ([maps/README.md](../maps/README.md)) |
| `tools/` | Developer tools: `addrmap.py` (with `le.py`), `peek.py`, `logo.py`; `pngtoc.c` and `bin2c.c`, which the build runs; `package.sh`, `gcc-bundle.sh`, `android.sh` |
| `packaging/` | What the packages need besides the program, and the release notes |
| `android/` | The Android app ([android.md](android.md)) |
| `tests/` | Input scripts and the Discord stand-in |
| `third_party/` | SDL3 headers, TinySoundFont, Nuked OPL3, TinyCC, Capstone, stb, fonts |
| `gen/`, `build/`, `orig*/` | Generated or local, ignored by git |

## Looking at the game

`gen/code_NNN.c` is the recompiled game, one function per guest function,
each instruction kept as a comment above its C code. Search it like a
disassembly:

```
grep -n "0049175d:" gen/code_*.c            # where an address lives
grep -n "call 0x490c75" gen/code_*.c         # callers
grep -n "0x60126c\]" gen/code_*.c            # uses of a global
awk '/^void f_00491732_orig\(void\)$/,/^}$/' gen/code_021.c | grep "/\*"   # one function as assembly
```

`gen/analysis.log` lists the analysis decisions and warnings.
`tools/peek.py ADDRESS [LENGTH] [--str]` prints the image's bytes at a
guest address, as the build has it. What is known about the game is in
[game-notes.md](game-notes.md).

## Running and debugging

```
build/resettlered -g /path/to/settlers2
build/resettlered-tcc                  # without -g: the launcher window
```

| Option | Use |
|---|---|
| `-g DIR` | game folder (default: the current one) |
| `--res WxH` | start in this size, up to 6144x3840, without saving it |
| `--fullscreen`, `--window` | borderless fullscreen or a window |
| `--ui-scale P`, `--map-scale P` | UI scale 100 to 300%, map scale 50 to 300% |
| `--scroll-speed P` | right-drag scrolling in percent; 100 is the original |
| `--music M` | `auto`, `fm`, `gm`, `ds` or `off` ([patches.md](patches.md#music)) |
| `--soundfont FILE` | a General MIDI SoundFont |
| `--ds-maps FILE` | take the maps and music of a Die Siedler DS cartridge image into the data folder, then exit |
| `--user-dir DIR` | another data folder |
| `--install DIR` | `resettlered-tcc`: copy a game folder into the data folder without the window |
| `--fps` | frame times in the corner of the window |
| `--nosound` | no sound and no music |
| `-- ARGS` | passed on to the game (`-- DT`, `-- ENG` for its language) |
| `-v`, `-v -v`, `-v -v -v` | info, debug, trace on stderr (`S2R_LOG=N` too). `resettlered.log` in the data folder always gets the info lines |
| `--headless` | no window |
| `--shots DIR`, `--shot-ms N` | where screenshots go; headless, one every N ms |
| `--script FILE` | timed input, see below |
| `--quit-after S` | exit after S seconds |
| `--wav FILE` | record sound effects to FILE and music to FILE.music.wav |
| `S2R_DESKTOP=WxH` | headless: pretend a screen size |
| `S2R_PHONE=WxH` | lay the launcher out as a phone of that size |
| `S2R_DISCORD_DIR=DIR` | look for Discord's socket only in DIR (on Windows a pipe name prefix); headless runs talk to Discord only with it |
| `S2R_UPDATE_URL`, `S2R_SOUNDFONT_URL` | point updates and the SoundFont download at a stand-in folder |
| `SDL_VIDEO_DRIVER=offscreen` | the launcher window without a window on screen |
| `LANG=de_DE.UTF-8` | the launcher's German texts |

A fatal error prints the guest registers and the guest call stack, exact
from the shadow stack. In a debugger, host frames named `f_XXXXXXXX_orig`
are guest addresses.

Headless runs follow the real clock, so screenshots of a game scene catch
whatever animation step the game reached; menus match pixel for pixel.
Without `--user-dir` a headless run writes into the game folder as in DOS
(`SAVE\RES.DAT`, `DATA\REMAP.DAT`) and keeps settings in memory. Scripts
that click settings run with `--user-dir` in a scratch folder.

### Input scripts

One action per line, times in seconds from the start, coordinates in game
pixels (the menus are 640x480); `#` starts a comment.

```
3.0 mouse 320 240        move the pointer
3.5 click 320 240        left click; "click 320 240 r" for the right button
4.0 down 500 400 r       press and hold (r right, m middle, else left)
4.2 rel 20 0             move by 20, 0 as a captured right-drag does
4.5 up 560 400 r         release
5.0 key 1c               press and release a set-1 scancode (hex)
5.5 wheel 2              mouse wheel, two steps away from the player
5.6 keydown 11           hold a key (W) ...
5.9 keyup 11             ... and let it go
5.8 resize 2560 1080     change the simulated or real window size
5.9 uiclick 400 239      click the overlay at design coordinates (800x600)
5.9 options              open or close the overlay
6.0 shot menu            save <shots>/menu.png
9.0 quit
```

The launcher's scripts click in its 800x600 design pixels and also know
`key NAME`, `choose PATH` (answers the next file dialog), `wheel X Y
STEPS` and `game ARGS` (`runtime/launcher.c` lists them).

| Script | Checks | Run with |
|---|---|---|
| `free-game.txt` | a free game starts and the map scrolls | |
| `resolution-menu.txt` | the resolution menu | |
| `observation-window.txt` | wheel zoom, and an observation window keeping the game's scale | `--res 1360x768` |
| `ui-scale.txt` | UI scale with the separate map, map clicks, minimap, zoom | `S2R_DESKTOP=2560x1440 --ui-scale 200 --map-scale 100` |
| `dynamic-res.txt` | resizing a running game across 16:9, 21:9, 1:1 and 16:10 | `S2R_DESKTOP=1600x900 --ui-scale 150 --map-scale 100` |
| `split-screen-scale.txt` | split screen with a separate map scale, resized to 21:9 | `S2R_DESKTOP=2560x1440 --ui-scale 200 --map-scale 100` |
| `ingame-options.txt` | the overlay from the game menu: UI scale, tabs, back to the game | a window, scratch `--user-dir` |
| `patches-page.txt` | the ReSettlered II pages: switching patches, settings, keys | scratch `--user-dir` |
| `seafaring.txt` | seafaring switched on, a free game | `--res 1360x768 -v` |
| `resettlered-maps.txt`, `ds-maps.txt` | a free game on the first map of each section | `--res 1360x768`; DS maps need a `--user-dir` filled by `--ds-maps` |
| `right-grab.txt` | the grabbed map follows a captured right-drag while the pointer stays | |
| `activity-window.txt` | the pointer stays at the activity window (`pointer_stays=0` for the old jump), and the window names a building after a click on a second spot (`activity_focus=0`: it does not) | `--res 1360x768`, scratch `--user-dir` |
| `discord.txt` | the Discord status off and on, against `tests/discord-standin.py` | `S2R_DISCORD_DIR` |
| `launcher.txt` | the launcher's first start with `orig/` and the DS image, then a game | `build/resettlered-tcc`, `SDL_VIDEO_DRIVER=offscreen`, `--quit-after 14` |

```
build/resettlered -g $GAME --headless --nosound --shots /tmp/shots \
    --script tests/scripts/free-game.txt

python3 tests/discord-standin.py /tmp/dc /tmp/dc.log 25 &
S2R_DISCORD_DIR=/tmp/dc build/resettlered -g $GAME --headless --nosound \
    --user-dir /tmp/user --script tests/scripts/discord.txt
```

On Windows the stand-in and `S2R_DISCORD_DIR` take a pipe name prefix
(`'\\.\pipe\s2r-test-'`) instead of a folder, since pipe names cannot
contain a backslash.

### Debug mods

The fastest way to watch a game function is a throwaway mod in
`mods/<name>/` that wraps it and prints with `mod_log`; deleting the
folder takes it out again ([mods/README.md](../mods/README.md)).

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

`--wav out.wav` records sound; Python's `wave` and `array` modules are
enough to check levels or pitch in a recording.

## Supporting another game version

| Version | `S2.EXE` sha256 | Config |
|---|---|---|
| German 1.51 | `9af818e837b1b34db72fe2e055e54f111a5258465d347915835488ad73051392` | `config/s2_v151.json` |
| English (UK) 1.51 | `38ad44d1d10313f5527771cdf7a11aab6cc7eaecc35e2753f3995f1fe9137613` | `config/s2_v151_en.json` |
| English (US) 1.51, GOG | `2ca89f363618ff012e29d21d064e39f5b0980b63c93306941ff5232c2cf066d5` | `config/s2_v151_gog.json` |

Builds of the game from the same sources keep the code and differ in where
things are, so the work is finding addresses, not rewriting patches. The
English and GOG versions were added this way.

1. Map the addresses from the German build to the new one:

   ```
   python3 tools/addrmap.py orig/S2.EXE NEW/S2.EXE 0x4a9064 0x617865 ...
   python3 tools/addrmap.py orig/S2.EXE NEW/S2.EXE \
       --header patches/s2/v151_de/addr.h > patches/s2/NEW/addr.h
   ```

   `addrmap.py` pairs the relocation records of both files and checks
   every result against the bytes at both places. A value marked `CHECK`
   needs a look by hand: compare the code that uses it in both builds'
   `gen/` ([game-notes.md](game-notes.md#the-english-build)).
2. Copy `config/s2_v151.json`, set `sha256`, replace the addresses in
   `extra_entries`, `extra_entry_ranges`, `mouse_xy`, `runtime_imm` and
   `relocate`, and point `patch_addresses` at the new table.
3. Build in separate folders (`GEN=gen/x BUILD=build/x`) and run the test
   scripts with screenshots. Menus may be laid out differently in another
   language, so look at every page the patches touch.

A build from other sources (another patch level) gets much more `CHECK`.
Its functions then have to be found by their instruction patterns, and a
patch whose function changed may need its own code for that version.

## Another hash for a known build

A player's `S2.EXE` that no config knows comes with the launcher's
[report](launcher.md#unknown-s2exe). `tools/exediff.py` reads it next to the
known builds and says what differs:

```
python3 tools/exediff.py report.txt orig/S2.EXE \
    orig-theotherversion/Settlr2G/SETTLER2/S2.EXE orig-gog/extracted/S2.EXE
```

| Result | Meaning | Next step |
|---|---|---|
| Header, stub and loader section the same, a few data pages differ | The known build with some bytes changed | If the `image` hashes of those pages match, only bytes the loader overwrites differ: list the hash (below). If they differ, list it only when no address of the config or the patches lies in those pages |
| One code page differs, every other page is the same | Code changed in place. The pages that call into it are unchanged, so its entries keep their addresses | List the hash only if the config and the patches use the page's addresses just as call targets, and say in the `why` that the build was not run. If they read or replace anything there, treat it as a new build |
| Several code pages differ | Patched code, so the config and the patches may not fit | Treat it as a new build |
| The loader section differs, nearly all pages differ | Another build | [Supporting another game version](#supporting-another-game-version) |

For each differing page the tool prints its address in the relocated image,
how much of it lies under fixup records and, when the report has them,
whether the `image` hash differs too. The loader overwrites the bytes under
fixups, so a page that differs only there is the same page in memory.
Reports before v1.2.10 have no `image` hashes; the coverage then shows how
much of the page could be involved. Neither hash says what the changed bytes
are.

A hash that passes goes into `sha256_variants` of that build's config
(`sha256` and a `why` with what the report showed). The recompiler and the
launcher then take the file like the known one. The game module is built
from the player's own file, so its bytes run as they are.
