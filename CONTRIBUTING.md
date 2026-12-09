# Contributing

Pull requests go against `main` and say what they change. How to build,
test and debug: [docs/development.md](docs/development.md).

## Rules

- The game's code is recompiled to C; DOS, DOS/4GW, the BIOS and the
  hardware are native C in `runtime/`. Neither DOSBox nor a CPU
  interpreter runs the game.
- Never commit anything of the game or made from it:
  `orig*/`, `gen/`, `build/`, `*.EXE`, `*.DAT` and the rest in
  `.gitignore`. The same goes for its artwork: the logo and icons in
  `assets/` are our own (`tools/logo.py`).
- Maps in `maps/` must be free to share: made for the project or
  licensed for it ([maps/README.md](maps/README.md)). Never the game's own,
  never those of Die Siedler DS.
- Addresses of the game go into `config/<version>.json` or
  `patches/s2/<version>/addr.h`, never into `runtime/` or the patch code.
  A new address goes into the table of every version
  (`tools/addrmap.py` maps it). Addresses in docs and comments are the
  German 1.51's.
- Text the player sees goes into the tables of each language:
  `patches/s2/lang_<code>.c` (through `lang()`), the launcher's
  `runtime/launcher_<code>.c` (through `tr()`), the overlay's in
  `runtime/overlay.c`. A translation or a new language:
  [docs/launcher.md](docs/launcher.md#languages).
- Gameplay changes are patches in `runtime/patchlist.h`, switchable,
  and off by default when they change how the game plays.
- Tests never use your real data or Discord. Scripts that click
  settings run with `--user-dir` in a scratch folder; Discord only through
  `tests/discord-standin.py` (`S2R_DISCORD_DIR`).

## Before a commit

1. `make` builds without warnings in `runtime/`, `patches/` and `mods/`
   (the generated code is compiled with `-w`).
2. `tests/scripts/free-game.txt` reaches the map at 1024x768 and at
   `--res 1920x1080`. Look at the screenshots.
3. A patch change is built and run on all three versions (German, English,
   GOG).
4. Changes to the map view (`zoom.c`, `camera.c`) also run
   `tests/scripts/observation-window.txt`; sound changes record with
   `--wav` and both files have signal.
5. The docs say what the change did, in the same commit (see below).

## Style

- C11 with GNU extensions, 4 spaces, Linux kernel brace style. Runtime code
  compiles with `-Wall -Wextra`.
- Comments say why, not what: DOS and x86 behaviour, why a heuristic
  exists, what a game structure means.
- Plain, factual prose in docs and comments. No em or en dashes.
- Commit messages are one line that describes the change.

## Docs

- A page says how things are now. When something changes, change the text
  in place; history is in git, not in the docs.
- Every fact lives on one page; others link to it.
- Facts go into tables and lists; prose stays at a few sentences per
  section.
- [docs/roadmap.md](docs/roadmap.md) is the checklist of what is planned:
  `[ ]` open, `[x]` done in one line, ticked in the commit that finishes
  it.
- [CHANGELOG.md](CHANGELOG.md) gets a section in the commit before each
  release tag: what changed for players, newest first, from
  `git log <last tag>..HEAD`. The release's notes are made from that
  section ([launcher.md](docs/launcher.md#packages-and-ci)), under the
  heading `## v1.2.8 (2026-12-09)`.
- [docs/game-notes.md](docs/game-notes.md) holds what is known about the
  game (see its first paragraph for what goes in).
