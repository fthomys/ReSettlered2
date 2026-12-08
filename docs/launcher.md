# Launcher

Players who download a release get one program per system and no build
tools: no make, no Python, no MSYS2. They point it at their game, and it
translates their `S2.EXE` on their machine. This page holds the plan, the
decisions and the state.

## What a release contains

| In the release (our code) | Made on the player's machine |
|---|---|
| Runtime (DOS services, video, sound, input) | `gen/`, the translated `S2.EXE` |
| Recompiler, in C | the machine code TinyCC makes from it |
| libtcc (TinyCC as a library) | the game module gcc/clang builds from it (Windows, Linux, Android) |
| gcc/binutils (Windows, Linux) or clang/lld (Android) | the game data the launcher copies |
| Launcher interface | maps exported from a Die Siedler DS cartridge |
| Patches, configs, headers (addresses, no game bytes) | |

Nothing derived from the game is distributed, as with the repository.
CI builds releases without game files, so nothing derived can get in.

Other recompilation projects (Zelda 64: Recompiled, Unleashed Recompiled)
ship built programs and take only the assets from the player. Unleashed
Recompiled's first-start wizard (game, required update, optional DLC,
"Add Files" or "Add Folder", unmodified files only) is the model for
ours, with the DS cartridge in the place of the DLC.

## For the player

1. Unpack the zip (`ReSettlered2.app` on macOS, an AppImage on Linux,
   `ReSettlered2.exe` with `SDL3.dll` on Windows) and start it.
2. First start: choose the Siedler II folder; the hash of `S2.EXE` picks
   the version, an unknown or modified file is refused with a message.
   Optionally choose a Die Siedler DS cartridge image for its maps and
   music (can be added later).
3. The launcher copies the game files into the data folder, so the game
   does not depend on a CD or USB stick, translates `S2.EXE`, lets the
   bundled compiler build the result (15 to 30 s on desktop, once
   per version) and starts.
4. Afterwards: play, settings, add DS maps, change the game folder, open
   the log.

## Decisions

- **TinyCC, in the program.** It compiles the 415,000 lines of `gen/` in
  0.45 s on an M4, so the program compiles them at every start and keeps
  no compiled cache. Its code is about twice as slow as clang `-O2` on an
  M4 and up to twelve times on Windows; see the measurements below. On
  Windows and Linux gcc builds the game module instead (owner,
  2026-12-08), on Android Termux's clang/lld builds it, and TinyCC stays
  for macOS and as the fallback.
- **Recompiler in C.** The Python recompiler (2600 lines) moves to C
  with Capstone linked in. The C version must write the same `gen/` byte
  for byte. Afterwards the build needs no Python; `tools/addrmap.py`,
  `peek.py` and `logo.py` stay as developer tools.
- **Own interface in C on SDL3**, no C++ and no large UI library. SDL3
  has native file and folder dialogs.
- **A launcher window of its own** (owner, 2026-12-05, after trying the
  page the game drew): one program, `ReSettlered II`, that opens the
  launcher first and starts the game as its child process when the
  player presses Spielen; afterwards the launcher is back. Players never
  need the command line. No music in the launcher. It replaces the
  launcher page in the game (`patches/s2/launcher.c`), whose limits were
  the game's menu music, no first start (no game files yet), one-line
  texts in 640x480 and a restart for another game folder. Contents:
  first start (welcome, game folder, check and copy with progress,
  optional Die Siedler DS image, translation with progress), main window
  (Spielen; the game found, with "change folder"; Siedler DS maps with
  their count and import; settings, including those that need a
  restart such as music, start resolution, fullscreen; the last error
  and the log), and after the game: the game's message when it ended
  with an error, a new start on exit code 2 (intro) and 3, as
  `SIEDLER2.EXE` did, the video itself once there is a Smacker player.
  Look: the game's background pictures behind it once the game files are
  there, the ReSettlered II logo, a dark plain background before that, a
  free font that comes with the program. Built in stages, each
  committed: window, font and first start; main window; settings.
- **Unsigned packages.** No Apple developer account and no Windows code
  signing certificate: macOS wants the app allowed once, Windows
  SmartScreen a click on "Run anyway". The owner asked for complete
  packages (2026-12-05): an installer for Windows, a DMG for macOS and an
  AppImage for Linux,
  built by GitHub Actions, nightly for `main` and as a release for each
  tag.
- **Mac first**, because development runs on one now; Linux is the main
  target and Windows follows.

## TinyCC measurement

TinyCC (mob branch of 2026-11-27) built on macOS ARM64 compiles `gen/`
and the patches without changes. For the comparison both programs used
the same runtime, built by clang as a shared library; only the game code
differed. Work per frame is the time from the end of one frame's wait to
the next frame (`tests/scripts/free-game.txt`, 900 frames, German 1.51,
Apple M4):

| | clang `-O2` | TinyCC |
|---|---|---|
| Compile `gen/` and the patches | about 5 s on 10 cores | 0.45 s on one |
| Work per frame at 1920x1080 | 1.8 ms | 3.4 ms |
| Work per frame at 3840x2160 | 2.5 ms | 4.5 ms |

On Linux x86-64 (Intel Core Ultra 5 125U) the measurement was rougher:
the CPU time of a whole `free-game.txt` run at 1920x1080 (17 s, menus
included) was 4.8 s with the GCC `-O2` program and 7.7 s with the TinyCC
one, not counting its 0.6 s of compiling. Both times include the
runtime, which GCC built in both programs, so the game code alone
differs by more than the factor of 1.6.

A frame may take 16.7 ms. TinyCC does not inline `static inline`
functions, so every `RD`/`WD` in the generated code is a call; emitting
those as macros is the first thing to try if a slower machine needs it.
TinyCC's ARM64 assembler has no `.incbin`, so the module reads
`image.bin` from the file instead.

On Windows (Ryzen 7 5800X3D, 240 Hz, 2048x1152 window, German 1.51) the
gap was far larger. After the dynamic resolution of #12 the game draws in
the window's full size, and the TinyCC program fell to 33 frames a
second in a free game and 16 to 18 with the action window open while the
map was dragged (28 to 54 ms of work per frame), where the GCC program
stayed at 1.8 ms. The same TinyCC code before #12 at the same size was as
slow; it had only run at the saved 1024x768 before. A sampling profile
put the time into the game's own renderer: the landscape (0x477388 and
what it calls) and the sprite routines at 0x4e0000 to 0x560000, spread
over many functions. `RD`/`WD` as macros for TinyCC brought 6.9 ms to 4.4
and the slow phases from 28 ms to 17, too little on their own (TinyCC
also folds a constant `MEM + address` into a 32-bit displacement, so
constant addresses would have to stay calls).

## The GCC module

With `gcc/` beside the program, the program builds the game module with
gcc after each translation (`module_build_gcc`, `runtime/module_tcc.c`):
every file of `gen/` and of the version's patches with `-O2` and the
headers TinyCC gets, on three quarters of the cores, largest file first,
into `gen/gcc/game.dll` (Windows) or `game.so` (Linux). The whole game
takes 15 s on 12 threads and about 25 s on 4 here; with it the game runs
as fast as the program of a plain make (122 to 126 frames a second in
the scene above, 2 to 5 ms of work). `gen/gcc/built.txt` or `failed.txt`
then hold `gen/source.txt`'s text: a module from other code is not
loaded, and a failed build is not tried again until the next translation
(Tools, Translate again). The game then runs on TinyCC's code as before,
and the launcher says so once.

- **Everything, not only hot functions.** ReSettlered IV builds only the
  functions its config lists as hot and reaches the rest through slots;
  Siedler II's `gen/` is small enough for gcc to take all of it, with no
  list per version and no slots.
- **Imports on Windows.** The module takes the runtime and the C library
  through the same `exports` table as TinyCC: the program writes
  `gen/gcc/imports.c` with a pointer `__imp_NAME` per name, a jump
  through it per function, and a table the program fills in after
  loading (`gcc_open`); variables are read through the pointers
  (`RT_DATA`, `S2R_GCC_MODULE` in `runtime/cpu.h`). An import library as
  in IV would not do: `ucrtbase.dll` has no `snprintf` or `fprintf` under
  those names, which the patches call. The file also holds the module's
  entry point, the call of the constructors between `__CTOR_LIST__`'s
  ends (the patches register in theirs) and `___chkstk_ms`, the stack
  probe gcc calls for frames of 4 KiB and more.
- **Linux** takes the runtime from the program's dynamic symbols
  (`-rdynamic` for `make tcc`) and links with `-Bsymbolic`; the
  constructors run when the module is loaded.
- **Android** ships Termux's `clang` and `lld` (`tools/android-clang.py`)
  inside the APK's native library directory (`libclang.so`, `liblld.so`
  and their dependencies, with `$ORIGIN` runpaths and unversioned `.so`
  names), compiles with `--target=...-linux-android29 -fno-stack-protector`
  on up to 4 cores and links with `liblld.so -flavor gnu -shared
  -Bsymbolic -z max-page-size=16384` against `libmain.so` (which also
  pulls in `libc.so` and `libm.so`), then marks `game.so` `0555` before
  `dlopen`.
- **macOS** has no bundled compiler yet and keeps TinyCC.
- **Zig instead of gcc** (Recompia ships Zig, that is clang, and builds
  the whole game on the player's machine) was weighed on 2026-12-08: one
  compiler for macOS too, but several hundred MB against 53 MB, and IV
  already ships gcc. The module code does not depend on the compiler.
- **gcc starts hidden** on Windows (`host_run_hidden`, from IV): started
  through SDL, every gcc opened a console window. Paths with umlauts and
  spaces work in both the data folder and the program's folder.
- **Builds from uncommitted changes** carry the program file's time in
  the stamp, so each translates (and builds its module) once, not at
  every start.

`tools/gcc-bundle.sh OUT` copies the gcc of the build system with what
it loads into `OUT` (53 MB from MSYS2 UCRT64), `tools/gcc-licenses.sh`
records the packages, their licence notices and source downloads, and
`tools/package.sh` puts both into the Windows and Linux packages and
builds a small module with the bundle as a check.

## Steps

1. **Runtime and game code apart** (done): the runtime takes everything
   from `gen/` through `GameModule` (`runtime/module.h`); x87 registers
   are `fpreg`, the same type in the runtime and in TinyCC's code.
2. **libtcc in the runtime** (done on macOS ARM64 and Linux x86-64):
   `make tcc` builds `build/resettlered-tcc` (1 MB, no game code), which
   compiles the `gen/` named by `--gen DIR` and the patches at start, in
   0.2 s on an M4 and 0.6 s on a Core Ultra 5 125U, and passes every
   test script. Details:
   - TinyCC sees only headers that come with the program
     (`runtime/tcclibc/`, TinyCC's own `include/`), so the player needs
     no C headers. Runtime and C library functions reach the game code
     through `tcc_add_symbol` (`exports` in `module_tcc.c`).
   - `lib/builtin.c` from TinyCC supplies `__builtin_parity`, `ctz` and
     `clz`. On x86-64 `lib/libtcc1.c` adds the helpers for conversions
     the processor has no instruction for (`__floatundidf`, `__fixxfdi`);
     ARM64 converts in hardware and does not need it.
   - Constructors (patch and mod registration) run through a small
     function compiled with the module; TinyCC names its constructor
     table with one underscore less on macOS.
   - Windows: TinyCC links the game code like a program that takes the
     runtime's functions and variables from a DLL (`tccpe.c`). Functions
     get a jump through the import table by themselves; variables have
     to be declared `__declspec(dllimport)`, which `RT_DATA` in
     `runtime/cpu.h` does for TinyCC on Windows only. TinyCC also calls
     its own `__chkstk` for stack frames of 4 KiB and more, so
     `lib/chkstk.S` from its `win32/lib` comes along. The first try on
     Windows failed for want of both (13 variables, starting with
     `cpu`). The recompiler declares the variables of `runtime_imm`
     (`video_custom_w/h`) in `gen/funcs.h` with `RT_DATA` too: without
     it TinyCC linked without a word, but the game code read the
     address of the import entry as the screen size, so a custom
     resolution on Windows ended with the heap full or a fill of
     negative length right after the mode switch.
3. **Recompiler in C** (done): `recomp/`, 4,400 lines with Capstone
   5.0.7 in `third_party/capstone`, wrote the same `gen/` as the Python
   recompiler byte for byte (44 files, 18 MB for the German 1.51) for
   all three versions, in 0.5 s instead of 3.9 s. The build uses it, and
   the Python version is gone; `tools/le.py` stays for `addrmap.py`.
   The window icon comes from `tools/pngtoc.c`, so the build runs no
   Python at all.
4. **Launcher** (in progress): first-start wizard, main page, log file,
   error window, DS maps in C.
   - Done: the launcher window. `resettlered-tcc` started without `-g`,
     `--gen` and `--headless` opens it (`runtime/launcher.c`), 800x600
     design pixels (the game's 640x480 times 1.25) scaled to the display,
     in German or English as the system is set or as chosen in its
     language window (the button "Language: English" at the top of the
     first start, or Einstellungen, Sprache, lists every language in its
     own name). On a phone (`ui_compact`, Android) the design is 400
     pixels high and as wide as the screen, buttons are 46 high (about
     9 mm), the main page has its buttons on stone left of the whole
     main menu picture, the pages below have two columns and Back in the
     top left corner, and the buttons that do nothing there (fullscreen,
     opening folders and the log) are left out. On the phone
     the first start puts its texts left and the two ticks right, split
     where both fit above the buttons (the small font on a 16:9 screen),
     the three buttons share the row, the main menu picture moves right of
     the name "ReSettlered II" where that is wider than the button column,
     and a tick takes taps from 10 design pixels above and below. The
     first start, in a framed window on a dark stone
     backdrop (on the desktop 20 design pixels taller than the other
     pages' windows, so the note under the second tick stays clear of the
     buttons), asks for the game folder, has two ticks: "Komfort-Patches
     einschalten" (on by default: keyboard camera, grabbing the map with
     the middle and the right button, wheel zoom, speed up to 4x) and
     "Spiel-Patches einschalten" (off by default: seafaring). Each switches
     every patch of its group in `runtime/patchlist.h`; off, that part
     plays as the original. Every patch can be switched later on the
     game's Patches page or the launcher's. Then it copies the game with a progress bar,
     offers the Die Siedler DS image and translates `S2.EXE`.
     Afterwards the window is built like the game's menus. The main page
     is the game's main menu picture (`GFX/PICS/SETUP010.LBM` of the copy,
     read by `runtime/lbm.c`; the English pictures get the game's title as
     text) with buttons where the game has its own: Spielen, Karten,
     Einstellungen, Werkzeuge, the red Beenden, and the version lines at
     the foot. Across from them, bottom right, "Weitere
     ReSettlered-Projekte entdecken" (owner's wish, 2026-12-07; on a phone
     above the version lines) opens a window that lists the owner's other
     recompilations, each with a line on what it is and "Auf GitHub
     öffnen"; for now that is ReSettlered IV. The list is `projects[]` in
     `launcher.c`, the texts are in `launcher_de.c` and `launcher_en.c`.
     The pages below use the options picture (`SETUP013.LBM`):
     Karten (Siedler DS maps, importing a `.swd`/`.wld` map into the
     copy's `WORLDS`, which the map chooser lists under "Eigene", checked
     and given a DOS name like the DS maps, `map_import` in `dsmaps.c`;
     opening that folder), Einstellungen (fullscreen, scaling, music, the
     SoundFont for General MIDI, the frame rate overlay, language, the log: normal,
     detailed or everything, which the window hands to the game as
     `-v`), Werkzeuge (another game folder, translating again, checking
     the copy, opening the saved games, the data folder and the log), and
     below it Patches (owner's wish, 2026-12-06: its own button on the main
     page instead of inside Einstellungen; the same list as the game's,
     sub-patches grey while their parent is off). The list scrolls in the room
     between its text and Zurück (`ui_scroll_begin` in `ui.c`): mouse
     wheel, a scroll bar at the right whose thumb can be dragged, and on a
     phone dragging the list, which then clicks nothing; what lies outside
     the room is cut off and takes no clicks. On a phone the column
     then holds five buttons and Beenden, 46 high, and the version lines
     go onto the foot of the picture.
     SoundFont (owner's wish, 2026-12-07: a button that fetches one, with
     a window that says under which license) opens a window above the
     page: Herunterladen fetches GeneralUser GS 2.0.3 by S. Christian
     Collins (31 MB) with `net_fetch` (`net.c`, the updates' curl or
     Java), checks its sha256 and keeps its license text beside it
     (`soundfont.c`); Datei
     wählen takes a `.sf2` of the player's own (checked for the RIFF form
     `sfbk`); Lizenz lesen opens the license on the author's GitHub. Either
     goes into `soundfonts/` of the data folder in place of what was there,
     and the button shows its name. The download shows its progress below
     the buttons. GeneralUser GS's license (v2.0) lets software use it and
     asks not to link to the author's download files but to offer a copy,
     so the file and `LICENSE.txt` are assets of this project's release
     `soundfont-generaluser-gs-2.0.3` (a pre-release, not latest, so the
     update check never sees it; the tag starts no CI run).
     `S2R_SOUNDFONT_URL` points the download at a stand-in folder for
     tests (curl takes `file://` while it or `S2R_UPDATE_URL` is set).
     While no SoundFont is found, a line above Zurück says that General
     MIDI needs one and FM none. With
     eight buttons the page starts them one row higher, so a message of
     two lines fits above Zurück. No package carries a SoundFont.
     Whatever goes wrong (copying, maps, translating, the game's end)
     opens an error window above the page with OK and Log öffnen. The
     look (`runtime/ui.c`): the buttons are drawn like the game's, a grey
     line, light stone edges at the top and left, black at the bottom and
     right, a mottled face in the shares of the game's own greens or reds,
     letters from yellow to orange; the faces, edges and the stone
     backdrop are made from noise at the game's pixel size, nothing is
     taken from the game but the pictures of the player's copy. Text in
     Alegreya Sans (a sturdy sans like the game's menu lettering), titles
     in the logo's blackletter (UnifrakturCook) with the II in Cinzel, as
     in the logo; stb_truetype renders
     them at the screen's pixel size. Tab moves a focus ring, Enter plays
     or confirms, Escape goes back or quits. The window draws only when
     something happens; a frame that handled a click or a key is followed
     by another at once, since the click may have changed a setting or
     the page after part of the frame was drawn. A click presses one
     button only (`click_taken` in `ui.c`): a window it opens, such as the
     languages or a question, is drawn in the same frame above the page,
     and before that rule the window's button under the pointer took the
     same click, so the language window closed as soon as it opened. On Windows it draws with
     SDL's software renderer: G-Sync's windowed mode runs the whole screen
     at the frame rate of a window with a Direct3D swap chain, so frames
     only on input made the screen flicker and an even sixty took a 240 Hz
     desktop down to sixty. In software a frame takes about 2 ms of CPU.
   - Done: the game as a process of its own. Play starts the program again
     with the window's options and `-g <data>/game --gen <data>/gen
     --launched`, after translating if `gen/source.txt` is out of date.
     The window hides meanwhile, reads what the game prints and comes
     back when it ends: with the runtime's fatal error, or the game's
     own "CRITICAL ERROR" and "OUTER MAIN LOOP ERROR" lines, or a crash's
     exit code. When the process cannot be started at all, the error
     window says so and shows the system's reason, not a crash with code
     -1. On exit code 2 (Intro) and 3 it starts the game again at
     once, as `SIEDLER2.EXE` did around its videos. Both processes append
     to the same `resettlered.log`; the game's console lines go there too
     (as `game:`), which they did not before.
   - Done: the launcher page the game drew (`patches/s2/launcher.c` and
     its `redirect` and `background` hooks in `menu.c`) is gone. Its
     limits were the menu music, no first start, one-line texts in
     640x480 and a restart of the program for another game folder.
   - Done: test scripts for the window (`tests/scripts/launcher.txt`,
     with `SDL_VIDEO_DRIVER=offscreen`), which answer the dialogs with
     `choose PATH`. Tested on Linux with the German, English and GOG
     copies; the system's dialogs and opening the log need a desktop and
     are not tried yet, nor are Windows and macOS.
   - Fixed, to be confirmed on Windows: the game's heap at 2560x1440
     (step 2: `video_custom_w/h` without `RT_DATA`; docs/roadmap.md). When the game ends
     with a heap error, the window copies the game's `HEAP.LOG` (the
     heap's blocks at that moment) into `resettlered.log`, so the log
     alone tells what happened.
   - Done: `resettlered-tcc --install DIR` checks the `S2.EXE` in `DIR`
     against the configs' sha256 and copies what the game opens into
     `game/` in the data folder: `S2.EXE`, `SETUP.INI`, `DATA`, `GFX`,
     `DRIVERS`, `SAVE`, `WORLDS` and GOG's `__support/save` (40 MB; GOG's
     folder has 353 MB with DOSBox, installer files, the intro and a CD
     image). It copies into `game.new/` and replaces `game/` only once
     the copy is complete; missing folders are reported before anything
     is written (`runtime/install.c`). The window copies the same way.
     A GOG folder from Heroic has neither `SAVE` nor `__support`; the
     game still starts, since `userdata.c` writes its `MISSION.DAT`.
   - Done: `--ds-maps FILE` (`runtime/dsmaps.c`, in both programs)
     copies the maps of a Die Siedler DS cartridge image into `dsmaps/`
     (and its two music pieces into `dsmusic/`) in the data folder and
     exits; it writes the same 106 files as the
     Python tool it replaces. The window calls the same function.
   - Done: the log goes to `resettlered.log` in the data folder too
     (with at least the info lines, the start before in
     `resettlered-previous.log`), and a fatal error opens a message box
     with the message and the log's path, except headless. Both
     programs have it; it matters most for the Windows GUI program.
   - Done: `build/resettlered-tcc -g DIR` translates the `S2.EXE` in
     `DIR` itself, into `gen/` in the data folder, and compiles that. The
     recompiler is linked into the program, which starts itself again as
     `resettlered-tcc --translate GAME_DIR OUT_DIR` for it: the
     recompiler never frees its memory (about 150 MB), and a crash in
     the analysis then ends only that process. Its messages go to the
     log, the last one into the fatal error. `gen/source.txt` names the
     program's revision and the `S2.EXE`'s sha256; while both match, the
     next start skips the translation (1.3 to 1.7 s). A program built
     from uncommitted changes (`+` in its revision) translates at every
     start, since its revision does not tell its recompiler apart. The
     configs come along in `tcc/config/`.
5. **Packages and CI** (built, not yet tried on Windows and macOS):
   `.github/workflows/build.yml` builds `make tcc` on Ubuntu 22.04, macOS
   15 (Apple Silicon, and Intel on `macos-15-intel`; the Intel DMG goes
   into the nightly only, as it is untried) and Windows (MSYS2 UCRT64)
   and packs it with
   `tools/package.sh`. Every push to `main` leaves the packages as
   artifacts of the run and in the pre-release `nightly` (named
   `nightly-<date>-<commit>`), which the CI deletes and makes anew each
   time; a tag `v*` makes a GitHub release with them, with
   `packaging/release-notes.md` above GitHub's list of changes, and a
   tag with a hyphen (`v0.2.0-rc1`) makes a pre-release. The notes of
   both end with a hidden line naming the commit and its time, for the
   updates (step 6).
   - Linux: an AppImage made by appimagetool. The program sits in
     `usr/bin/` with `tcc/` and `maps/` next to it, SDL3 in `usr/lib/`
     with the program's run path set to `$ORIGIN/../lib`, and
     `resettlered2.desktop` with the icon. SDL3 is built from source on
     the oldest runner, so the package runs on systems with glibc 2.35 or
     newer. The AppImage from the CI passes `tests/scripts/launcher.txt`
     (first start, DS maps, a game and back).
     The same program also comes as `ReSettlered2-VERSION-linux-x86_64.tar.gz`
     (owner's wish, 2026-12-06): a folder `ReSettlered2/` with
     `resettlered2`, `lib/` holding SDL3 (run path `$ORIGIN/lib`), `tcc/`,
     `maps/`, the licenses, the README, the `.desktop` file and the icon,
     to unpack anywhere. It does not update itself (the updater only
     replaces an AppImage); the data folder is the same as the AppImage's.
   - macOS: `ReSettlered2.app` in a DMG with a link to Applications. The
     program is `Contents/MacOS/ReSettlered2`, `tcc/` and `maps/` are in
     `Contents/Resources/` (where `SDL_GetBasePath` points in an app),
     SDL3 (built for macOS 11) in `Contents/Frameworks/`, signed ad hoc
     after the paths were changed, as Apple Silicon requires.
   - Windows: `ReSettlered2.exe` with `SDL3.dll` and every other MSYS2
     DLL it needs (read from the import tables with `objdump`; today
     `libwinpthread-1.dll` and `libiconv-2.dll` too), as a zip and as an Inno Setup installer
     (`packaging/windows/installer.iss`, Inno Setup 6.7 or newer). It
     installs for the current user without a question about it
     (`/ALLUSERS` installs for everyone), speaks German or English after
     the Windows display language and asks only when that is neither,
     and says on its first page which copies of the game ReSettlered II
     needs. It is dark like the launcher whatever Windows is set to, with
     pictures from `tools/logo.py`: the launcher's stone behind the pages,
     a framed window with the logo and the name (the II in Roman
     capitals, Cinzel, as in the logo and the launcher's title, since the
     blackletter's I reads as J) on the first and last page, the R in
     the corner of the others, each in the sizes for 100 to 250 percent
     display scaling. It adds a Start menu entry and a desktop icon (a
     tick), skips the summary page, removes `ReSettlered.exe` and the
     shortcuts of a version from before the II (same AppId, so it
     installs over one), and when it uninstalls it asks
     whether to delete the data folder too (No by default; a silent
     uninstall keeps it). The program has the logo as its icon
     (`packaging/windows/resettlered.rc`, which also carries the
     manifest that makes the process code page UTF-8). Installing and the launcher
     work on Windows 11; linking the game code did not (see step 2). The
     runner's git checked out with CRLF, which MSYS2's git took for
     changes, so the program carried a `+` in its revision and
     translated at every start; the CI turns `core.autocrlf` off.
   - Every package carries the licenses of ReSettlered II and of what is
     built into it (`licenses/`) and a short README for players
     (`packaging/README.txt`). `make dist` makes the package of the
     system it runs on.
6. **Updates** (built; tested on Windows against a stand-in, not yet
   against GitHub, Linux or macOS): `runtime/update.c`. The owner chose
   the releases as the default channel, a look at every start of the
   launcher, and a question before installing. Settings has "Updates:
   stable / nightly / off", Tools "Check for updates". The launcher
   reads the channel's release through the GitHub API (`releases/latest`
   or `releases/tags/nightly`; artifacts of a run need a login, releases
   do not) and takes the line the CI wrote into its notes,
   `<!-- resettlered-build sha=... time=... version=... -->`: a commit
   other than its own and made later (`rt_revision_time`, the commit's
   time the Makefile writes into `version.h`) is newer. Then the main
   page says which version is there, with an Update button; a page with
   the download's progress follows, and the launcher quits once the new
   version takes over.
   - The system's `curl` fetches (Windows 10 and 11 and macOS ship it),
     so the program has no TLS code. It runs as a background process,
     which gives no console window on Windows and no exit code, so curl
     writes its result and its error message into files in
     `<data folder>/update/`; any error message counts as a failure, also
     when part of the file came. curl speaks only HTTPS, redirects
     included (`file://` too while `S2R_UPDATE_URL` or `S2R_SOUNDFONT_URL`
     is set), gives up when less than 1 KB/s arrives for 30 seconds, and
     an asset name with `/`, `\` or `..` counts as no asset.
   - The download is installed only when its sha256 matches the
     `digest` (`sha256:...`) GitHub lists for the asset in the release's
     JSON; with another hash or no digest, the file is deleted and the
     update fails. That catches a file changed on the way or in a cache,
     not a release made with the GitHub account itself (signed releases
     would; not done). Tested with the stand-in: a wrong, a missing and
     a matching digest in upper case.
   - Windows: the installer runs with `/SILENT /RELAUNCH=1` over the
     installed program, which it finds by its AppId, and starts it again
     (`installer.iss`, the `Relaunch` check). The update of an
     `/ALLUSERS` install asks for administrator rights again; the program
     still starts with the rights of the user who clicked Update
     (`runasoriginaluser`), not as administrator. Only a program the
     installer put there updates itself (`unins000.exe` next to it), not
     the zip.
   - Linux: the AppImage (`$APPIMAGE`) is downloaded next to itself and
     renamed over the old one, then started.
   - macOS: the DMG is mounted with `hdiutil`, the app copied with
     `ditto` next to the old one and swapped in, then opened. When the
     new one cannot take the old one's name, the old one goes back.
   - Android: the check goes through Java's HTTPS instead of curl, and
     the update button opens the APK in the browser; the system's
     installer puts the download over the app (docs/android.md).
   - A program built from the source never looks (its Tools button says
     git updates it). Test scripts look only with `S2R_UPDATE_URL`,
     which points the launcher at a stand-in, a folder with
     `releases/latest` and `releases/tags/nightly` as `file://` URLs.
   - Going back is allowed: a release installed over a newer nightly, or
     an older release over a newer one. settings.ini keeps `last_build`,
     the commit time in minutes of the build that started last; a build
     older than that says so once at start ("Ältere Version", with both
     dates) and that saved games, settings and game files stay as they
     are, then takes its own time as `last_build`. Builds outside git
     (time 0) do not look. On Android this needs the app removed with
     its data kept first (docs/android.md).
