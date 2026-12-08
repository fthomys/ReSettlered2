# Continuation

Handoff from the Linux machine to the Windows PC (2026-12-05). Start
here, then `CLAUDE.md`, `docs/launcher.md` and `docs/roadmap.md`. Delete
this file once the open points below are done or live in the docs.

## Working conventions

- Answers in German; code, comments, docs and commit messages in English.
- No em or en dashes anywhere. No AI trailers in commits (no
  `Co-Authored-By`, no "Generated with").
- Load the `antislop`, `antislop-ui` and `antislop-copywriting` skills
  (mode DURING) before writing code, UI or docs. Comments say why.
- Docs, `README.md`, `CLAUDE.md` and `.claude/memory/` change in the same
  commit as the code. After editing `.claude/memory/`, copy it into
  Claude Code's memory folder of the checkout (see Setup).
- Never commit game files or anything made from them (`orig*`, `gen/`,
  `build/`, `dist/`).
- Commit and push go to `main` directly. Do not rewrite the history.
- Product decisions (defaults, names, what a feature should do) are asked
  as multiple-choice questions before building.
- Players never need a command line: everything they do goes through the
  launcher window.
- Look at screenshots before calling visual work done. Patch changes are
  tested on every game version at hand (on this PC only the German 1.51).
- Test runs use `--user-dir` in a scratch folder, never the real data
  folder; Discord only through `tests/discord-standin.py`.

## Setup on the Windows PC

The clone is `C:\Users\fthom\projects\ReSettlered`, with the German 1.51
in `orig/` inside it. MSYS2's shell starts in its own home folder
(`/home/fthom`, which is `C:\msys64\home\fthom`); Windows drives are
`/c/`, `/d/`, so the clone is `/c/Users/fthom/projects/ReSettlered`.

1. MSYS2 (`winget install MSYS2.MSYS2`), then in the **MSYS2 UCRT64**
   shell from the Start menu (not "MSYS2 MSYS"):
   ```
   pacman -S --needed make diffutils git zip mingw-w64-ucrt-x86_64-gcc \
       mingw-w64-ucrt-x86_64-sdl3 mingw-w64-ucrt-x86_64-pkgconf mingw-w64-ucrt-x86_64-python
   echo 'cd /c/Users/fthom/projects/ReSettlered' >> ~/.bashrc   # start in the clone
   git config --global core.autocrlf false
   ```
2. Bring the clone up to date; the repository is now `fthomys/ReSettlered2`
   (GitHub forwards the old name, but set it once):
   ```
   cd /c/Users/fthom/projects/ReSettlered
   git remote set-url origin git@github.com:fthomys/ReSettlered2.git
   git pull
   ```
3. Build and start:
   ```
   make -j tcc                  # build/resettlered-tcc.exe, the player program
   build/resettlered-tcc.exe    # opens the launcher window
   make -j GAME=orig            # build/resettlered.exe, game code linked in (developer build)
   ```
4. Claude Code runs in PowerShell in the clone and builds through MSYS2:
   ```
   $env:MSYSTEM = "UCRT64"
   C:\msys64\usr\bin\bash.exe -lc "cd /c/Users/fthom/projects/ReSettlered && make -j tcc"
   ```
5. Copy `.claude/memory/*` into Claude Code's memory folder for this
   checkout (`%USERPROFILE%\.claude\projects\<checkout path with dashes>\memory\`),
   and back again before committing changes to it.

Where things are on Windows: the data folder is `%APPDATA%\ReSettlered2`
(the copy of the game, `gen\`, the saved games under `s2_v151\SAVE`,
`settings.ini`, `resettlered.log`); a folder `%APPDATA%\ReSettlered` from
before the rename moves there on the first start. The installer puts the
program into `%LOCALAPPDATA%\Programs\ReSettlered2`; an older install
stays in `...\Programs\ReSettlered` and is updated in place.

Tests on Windows: the headless commands of `CLAUDE.md` work in the UCRT64
shell with `.exe` names; the launcher test needs
`SDL_VIDEO_DRIVER=offscreen`; the Discord stand-in takes a pipe prefix
(`S2R_DISCORD_DIR='\\.\pipe\s2r-test-'`). The GOG copy is in
`orig-gog/extracted/` here too (unpacked from the installer with
`innoextract --gog`, from MSYS2's `mingw-w64-ucrt-x86_64-innoextract`);
the English and DS copies are only on the Linux machine.

## State

Everything is pushed to `main`. The latest commits:

| Commit | What |
|---|---|
| `92d430a` | The launcher window in the look of the game's menus: pages Karten, Einstellungen, Werkzeuge, error windows, map import into "Eigene", log level setting |
| `9f99176` | Windows installer in German and English with pictures in the launcher's look; the launcher redraws at once after a click |
| `cfc69f1` | Heap diagnostics: `patches/s2/heap.c` logs large heap requests at the detailed log level; the launcher copies `HEAP.LOG` into `resettlered.log` after a heap error |
| `eff4a44` | Fix for custom resolutions on Windows (`video_custom_w/h` were declared without `RT_DATA` in `gen/funcs.h`); right-drag grabs the map (setting `drag_board`); diagonal right-drag no longer loses fractions |
| `55edbf7` | Renamed to ReSettlered II: display name "ReSettlered II", files, folders and the repository "ReSettlered2", data folder moved automatically, Discord hover text in the game's language |

What the program is and does: `README.md`; how the launcher, the
packages and CI work and why: `docs/launcher.md` (steps 4 and 5); the
TinyCC details for Windows: `docs/launcher.md` step 2.

## Check first on Windows

Confirmed on Windows on 2026-12-05 with the nightly: the game runs, and a
custom resolution (2560x1440) works. The pointer jumping near the top
edge (maximized window, zoom 250) is fixed in `patches/s2/present.c`; see
`docs/architecture.md`, Video and frame pacing.

Still open:

1. On Linux: confirm `FN_WINDOW_RUN` for EN (`00486b50`, taken from the
   offset of the neighbouring functions) with `tools/addrmap.py` and run
   the test scripts on it. GOG (`00486690`) is confirmed and tested on
   Windows.
2. Right-drag in a game: grabbing the map is the default with the
   ReSettlered II improvements; "Rechts ziehen: Wie im Original" on the
   ReSettlered II page gives the old direction, which in fullscreen
   should now move evenly on diagonals. Since 2026-12-08 grabbing the
   map captures the pointer too (tested headless on Linux with
   `tests/scripts/right-grab.txt`): on Windows, check in the window and
   in fullscreen that the pointer stays put during a long grab, the map
   does not stop at the screen edge, and the pointer does not jump after
   the release.
3. The installer from the CI (artifact of the latest run on `main`):
   language picked from Windows, the dark pictures, installing over the
   old ReSettlered install (old `ReSettlered.exe` and shortcuts go away),
   the question about the data folder when uninstalling.
4. The move of `%APPDATA%\ReSettlered` to `ReSettlered2` on the first
   start of the new version.
5. Discord: the hover text on the logo. The name above the status comes
   from the application in Discord's developer portal and is renamed
   there by hand.
6. The launcher's settings page reacting at once.

## Next, in this order

- Dependencies brought up to date on 2026-12-05: Capstone 5.0.9 (gen/
  byte-identical for DE and GOG), SDL headers 3.4.22, Android plugin
  9.5.3 with Gradle 9.9.3 and SDK 37. SDL 3.4.22, TinyCC mob 79ba990,
  TinySoundFont, Nuked OPL3 and stb were already the newest; NDK 31 is
  only a preview, Capstone 6 only an alpha.
- v1.0.0 is released (2026-12-05). The Intel Mac package
  (`-macos-x86_64.dmg`) is built by the CI for the nightly only; the
  owner wants to try it on their Hackintosh some other time, and only
  then should it go into a release (remove the `rm` in the release job).

0. The music of Die Siedler DS (`--music ds`, runtime/dsmusic.c) follows
   menu and game, the game's music switch and its volume (measured on
   Windows). The .nds import through the Android picker works in the
   emulator (content:// copied first); not tried on the phone yet (the
   owner has the image in Download/S2GOLD).
1. Whatever the checks above turn up. Android (docs/android.md, "Open"):
   the launcher has its phone layout and the game Speed and Pause
   buttons in the top right corner (the owner dropped the side bar: the
   game gets the full width), menus centred with blurred sides, and phone
   resolutions in lines. The owner wants the
   touch UI to be thorough and not cheap: stage 2 is building roads by
   dragging a finger, stage 3 a magnifier under a held finger and a ring
   menu on building sites. The owner also asked whether the game's own
   bottom bar (globe, map, building help) could be replaced by larger touch buttons, and wants larger game windows on a phone. Then start the game on the owner's arm64 phone,
   which has not run since the arm64 fixes (MEMBASE, lib-arm64.c), and
   set up the CI keystore secret.
2. Updates: built (docs/launcher.md step 6), tested on Windows against
   a stand-in only. To try for real: after the push the CI makes the
   pre-release `nightly`; install it, set Settings, Updates to nightly,
   push something, start the launcher and press Update. On Linux and
   macOS nothing is tried yet. The first release (tag `v0.1.0`) gives
   the stable channel something to offer.
3. Translating the map editor `S2EDIT.EXE` too, started from the
   launcher's Werkzeuge page.
4. The Smacker videos (intro, credits) with a player, and `--install`
   copying `VIDEO`.
5. Makefile: `make` without `GAME` builds the player program; the build
   with linked-in `gen/` becomes a developer target.
6. Making the community's unofficial patch work.
7. Trying the DMG on the Mac.
8. More for the launcher: listing and removing imported maps, the saved
   games (open, back up), an about page with the licenses.

## Pitfalls

- TinyCC on Windows reaches the runtime's variables only through
  `__declspec(dllimport)` (`RT_DATA` in `runtime/cpu.h`). A variable that
  game code or a patch uses needs it in every declaration, including
  ones the recompiler writes. A missing one can link without a word and
  then read the import entry's address instead of the value.
- The game holds its own pointer still while the right button is down;
  code that follows the mouse during a right-drag uses
  `input_host_pointer`.
- The map chooser's buttons are narrow: its section stays "ReSettlered".
- `tests/scripts/settings-pages.txt` clicks by position; a new row on a
  ReSettlered II page moves the buttons below it.
- MSYS2's git sees CRLF checkouts as changed files, which gives the
  program a `+` revision and translates `S2.EXE` at every start: keep
  `core.autocrlf` false.
