# ReSettlered II

Static recompiler for Die Siedler II Gold (1.51: German, English and GOG
`S2.EXE`, Watcom C++ under DOS/4GW): the game's x86 code is translated to C
before the build and linked with a native SDL3 runtime. Start with
`docs/README.md`; the rules for changes are in `CONTRIBUTING.md`.

@.claude/memory/MEMORY.md

The files linked there are the project memory carried between machines
(`.claude/memory/`). Claude Code's own memory for this checkout lives under
`~/.claude/projects/<path>/memory/`; on a new machine, copy
`.claude/memory/*` there, and copy back what changed before committing.

## Rules

- No DOSBox and no DOS emulation of any kind. Game code is recompiled; DOS,
  DOS/4GW, BIOS and hardware services are native C in `runtime/`.
- Never commit game files or anything derived from them: `orig/`, `gen/`,
  `build/`, `*.EXE`, `*.DAT` and the rest in `.gitignore`. Every player
  supplies their own copy. Game directories inside the checkout are named
  `orig*` so git ignores them.
- Commit only when the owner asks. Commit messages are one line that
  describes the change.
- Answer in the owner's language (German or English).
- Before writing code, comments or docs, load the `antislop` and
  `antislop-copywriting` skills (mode DURING) if you have them, and run the
  antislop check on every draft before showing or committing it. Comments
  explain why, not what. No em or en dashes anywhere.
- Game-specific addresses go into `config/<version>.json` or
  `patches/s2/<version>/addr.h`, never into `runtime/` or the patch code.
  A new address goes into every version's table (map it with
  `tools/addrmap.py`), and patch changes are tested on every version.
  Addresses in docs and comments are the German 1.51's.
- `maps/` takes only maps that are free to share (made for the project or
  licensed for it), never the game's own; see `maps/README.md`.
- Nothing of the game's artwork goes into the repository either; the logo
  and icons in `assets/` are our own (`tools/logo.py`).
- Tests never talk to the owner's real Discord: headless runs connect
  only with `S2R_DISCORD_DIR`, pointed at `tests/discord-standin.py`.
- Text the player sees goes into the tables of each language, never as a
  literal in the code: `patches/s2/lang_<code>.c` (UTF-8, through
  `lang()`), the launcher window's `runtime/launcher_<code>.c` (through
  `tr()`), the overlay's in `runtime/overlay.c`
  ([launcher.md](docs/launcher.md#languages)).
- Keep `docs/`, `README.md`, this file and `.claude/` up to date with
  every change, in the same commit as the change. A change is not done
  while they describe the old state.

## Docs

- Everything public is in English: docs, comments, commits, the memory.
  German appears only as a quote of the game's own German texts, with
  the English meaning beside it.
- A page describes how things are now. When something changes, replace
  the text where it stands; never append a dated note. History is in git:
  no "owner's wish, date", no test logs, no story of how a bug was found.
- Every fact lives on one page; other pages link to it.
- Facts go into tables and lists; prose stays at a few sentences per
  section. Rough sizes: `README.md` about 200 lines, a page in `docs/`
  about 250 (`game-notes.md` excepted).
- `README.md` is for players: the header with logo, badges, download
  buttons and links, then features, quick start, common problems, where
  the files are, reporting problems. Building, options and internals go
  into `docs/`.
- `docs/roadmap.md` is the checklist of what is planned: `[ ]` open, `[x]`
  done in one line, ticked in the commit that finishes it.
- `CHANGELOG.md` gets a section in the commit before each release tag:
  what changed for players, from `git log <last tag>..HEAD`. The CI makes
  the release's notes from it and stops a tag that has none: run
  `tools/release-notes.sh <tag>` before tagging.
- `CREDITS.md` lists third-party code and what the packages bring;
  `PRIVACY.md` says when the program goes online and what it sends. Both
  change with the code they describe.
- `LEGAL.md` says what must never be shared, whom rights holders write
  to and what is deleted from issues. It changes when the launcher keeps
  something new from the player's copy.
- `docs/game-notes.md` holds what is known about the game and is needed
  again: addresses, structures, formats, how a system of the game works,
  the game's own bugs. Not every change goes there: not what our patches
  do (that is the code and `docs/patches.md`), not test runs, not dates.
  A finding goes in once, in its section, and is corrected there.
- `.claude/memory/` stays short: one fact per file, only what the docs and
  the code do not say (the owner's decisions with their reasons, how they
  want the work done).

## Commands

```
make GAME=orig                     # recompile (when tools/config change) and build
make run GAME=orig
build/resettlered -g orig --headless --nosound --shots /tmp/s \
    --script tests/scripts/free-game.txt          # headless check with screenshots
tools/peek.py 0x5fd7cc 40 --width 20               # bytes of the image at a guest address
make -j GAME=orig-theotherversion/Settlr2G/SETTLER2 GEN=gen/en BUILD=build/en
make -j GAME=orig-gog/extracted GEN=gen/gog BUILD=build/gog
python3 tools/addrmap.py orig/S2.EXE orig-theotherversion/Settlr2G/SETTLER2/S2.EXE 0x5f7928
build/resettlered --headless --user-dir $SCRATCH/user --ds-maps orig-nintendo-ds/s2.nds   # DS maps for a --user-dir
python3 tests/discord-standin.py $SCRATCH/dc $SCRATCH/dc.log 30 &             # then S2R_DISCORD_DIR=$SCRATCH/dc
python3 tools/logo.py                              # redraw assets/ (needs Pillow)
make tcc                                           # build/resettlered-tcc: translates S2.EXE and compiles it with TinyCC at start
tools/gcc-bundle.sh build/gcc                      # gcc beside it: builds the game module with gcc after translating (docs/launcher.md)
build/resettlered-tcc -g orig --headless --nosound --user-dir $SCRATCH/user --script tests/scripts/free-game.txt
build/resettlered-tcc --headless --user-dir $SCRATCH/user --install orig   # copy the game in without the window
SDL_VIDEO_DRIVER=offscreen build/resettlered-tcc --user-dir $SCRATCH/user --shots $SCRATCH/s \
    --script tests/scripts/launcher.txt --nosound --quit-after 14            # the launcher window, no window on screen
make dist                                          # the package for players of this system (tools/package.sh)
git tag v0.1.0 && git push origin v0.1.0           # CI makes a release; pushes to main leave nightly artifacts
```

On Windows (`docs/porting.md`) the same commands run in an MSYS2 UCRT64
shell and the program is `build/resettlered.exe`. From another shell:
`MSYSTEM=UCRT64 /c/msys64/usr/bin/bash.exe -lc "cd $PWD && make -j GAME=orig"`.
The Discord stand-in there takes a pipe name prefix instead of a folder:
`S2R_DISCORD_DIR='\\.\pipe\s2r-test-'`.

On macOS (Apple Silicon, `brew install sdl3 pkgconf`) the commands
are the same and build a native ARM64 program. Socket paths are limited
to 104 bytes, so the Discord stand-in listens under `$TMPDIR`
(`"${TMPDIR%/}/s2r-test-dc"`), not in the scratchpad. Only `orig/` exists
on the Mac.

Android (`docs/android.md`): `tools/android.sh [abis]` builds the APK
under `build/android/` (never committed); the emulator is the AVD
`Pixel_9_Pro` (`emulator-5554`), on Linux `Medium_Phone_API_37.0`, started
with its window (without one it crashes) and with Android Studio's `jbr`
from JetBrains Toolbox as `JAVA_HOME`. adb from MSYS needs
`MSYS_NO_PATHCONV=1`, and the owner's phone runs only what they asked to
install.

The game directories used for testing, all ignored by git:

| Directory | Game |
|---|---|
| `orig/` | German 1.51 |
| `orig-theotherversion/Settlr2G/SETTLER2/` | English (UK) 1.51; the `Settlr2G/` level above it is another German copy |
| `orig-unknown/Settlr2G/SETTLER2/` | the same English (UK) 1.51 again |
| `orig-gog/extracted/` | GOG's English (US) 1.51, unpacked from the installer; has no `SAVE/` (it is in `__support/save/SAVE`, which the runtime fills the data folder from) |
| `orig-gog-german/`, `orig-gog-french/` | GOG's German and French editions (`innoextract --gog`): their `S2.EXE` is the German and the English (UK) 1.51 one, so they use `s2_v151` and `s2_v151_en`; no `SAVE/`, as above |
| `orig-gog-polish/` | GOG's Polish edition: the English (UK) `S2.EXE` with two bytes changed, run by `s2_v151_en` through its `sha256_variants` |
| `orig-nintendo-ds/s2.nds` | the owner's cartridge image of Die Siedler DS (European, AUZP), the input of `--ds-maps`; unpack it only into the scratchpad, and never commit the maps taken from it |

Headless runs without `--user-dir` write into the game directory (its
`SAVE/`, `DATA/REMAP.DAT`); scripts that click settings run on a copy of
the game directory or with `--user-dir` pointing into the scratchpad, never
at the owner's real data folder. Patch changes are tested on all three
versions. Look at screenshots before calling a visual change
done.
