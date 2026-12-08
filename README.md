# ReSettlered II

Static recompilation of *Die Siedler II Gold Edition* (*The Settlers II Gold
Edition*, DOS, 1997) to native code. A recompiler (`recomp/`) translates the
game's 32-bit DOS/4GW executable into C, and a small runtime replaces DOS, DOS/4GW
and the PC hardware with SDL3 and ordinary host calls. No DOSBox, no CPU
emulator: the game code runs as compiled C.

The repository holds no game files. You need your own copy.

The project was called ReSettlered until December 2026; the II keeps the
name free for other games of the series. Files and folders on disk are
named `ReSettlered2` (`ReSettlered2.exe`, the data folder), and the old
data folder moves to the new name on the first start.

## Download

[Releases](https://github.com/fthomys/ReSettlered2/releases) have a
package for each system; the newest build of `main` is the pre-release
[nightly](https://github.com/fthomys/ReSettlered2/releases/tag/nightly),
made anew for every push:

| System | Package |
|---|---|
| Windows 10 and 11, 64 bit | `ReSettlered2-…-windows-x86_64-setup.exe`, an installer that needs no administrator rights, or the same as a `.zip` to unpack anywhere |
| macOS 11 or later, Apple Silicon | `ReSettlered2-…-macos-arm64.dmg`: drag ReSettlered II into Applications |
| macOS 11 or later, Intel | `ReSettlered2-…-macos-x86_64.dmg`, only in the nightly so far: built, not tried on a Mac |
| Linux x86-64 | `ReSettlered2-…-linux-x86_64.AppImage`: make it executable and start it; or `ReSettlered2-…-linux-x86_64.tar.gz`: unpack it anywhere and start `resettlered2` (no updates from inside, unpack a new one instead) |
| Android 10 or later, early test | `ReSettlered2-…-android-arm64.apk` (phones) or `ReSettlered2-…-android-x86_64.apk` (emulator): install it, copy your game folder onto the phone and choose it in the app ([Android](#android-early-test)) |

They hold the launcher program, no game code. Its first start asks for
the folder your Siedler II is installed in, copies the game from there and
translates `S2.EXE` on your machine (see [The launcher
build](#the-launcher-build)). The packages are not signed: Windows
SmartScreen wants "More info", then "Run anyway", and macOS wants the app
allowed once under System Settings, Privacy & Security ("Open Anyway").
Once installed, the launcher looks for a newer release at every start
and offers it on its main page; under Settings it can follow the nightly
builds instead, or not look at all.

## Status

| Part | State |
|---|---|
| Startup, menus, free game, map rendering | works |
| Keyboard, mouse | works |
| VESA 640×480 / 800×600 / 1024×768 | works |
| Dynamic resolutions up to 6144×3840, independent UI and map scale | works; adapts to window/screen size, frame included |
| Frame limiter (60 fps) | works |
| Sound effects | works |
| Music, General MIDI | works with a SoundFont (launcher Settings, or `make soundfont`) |
| Music, FM synthesis (AdLib/Sound Blaster sound) | works; the drivers are recompiled from the game's `DRIVERS/` |
| Map zoom with the mouse wheel (100% to 600%) | works |
| ReSettlered II pages (main menu and live in-game overlay): patches to switch (game speed, smooth camera, seafaring, ...), display, scale and music settings | works |
| Harbours and ships in free games | can be switched on; the harbour is offered, ships and expeditions are not tested in play yet |
| ReSettlered II maps in the map chooser | works; `maps/` holds them, the chooser lists them under "ReSettlered" |
| Discord status ("Rich Presence"): menu or game, kind of game, map, time | works; on by default, can be switched off under ReSettlered II, Settings |
| Window and task bar icon | works; the R of the ReSettlered II logo |
| Maps from Die Siedler DS | works; `--ds-maps` takes them from your own cartridge image, the chooser lists them under "Siedler DS" |
| Music from Die Siedler DS | works; `--ds-maps` takes it along, the music setting "Siedler DS" plays it with the game's music switch and volume |
| Launcher window (`make tcc`): first start with your game folder and DS image, copies the game in, translates `S2.EXE` itself, starts the game | works on Linux, Windows and Android; on macOS not tried yet |
| Launcher updates from GitHub (stable or nightly) | built; tried on Windows against a stand-in, not yet with a real release |
| Packages: Windows installer and zip, macOS DMG, Linux AppImage and tar.gz, Android APK, built by GitHub Actions | built for every push to `main` and every tag `v*`; the AppImage passes the launcher test, the DMG is not tried yet |
| Mods (C code that replaces or wraps game functions) | works, see [mods/README.md](mods/README.md) |
| Credits | work; without the CD the German and English (UK) versions show them on the options page's picture |
| Intro video (`VIDEO\INTRO.SMK`) | not played yet, as there is no player for Smacker videos; "Intro" ends the game, and the launcher window starts it again |
| Map editor (S2EDIT.EXE) | not supported |
| Linux | tested |
| Windows 11 (x86-64, built with MSYS2) | tested with the German 1.51 |
| macOS (Apple Silicon, native ARM64) | tested with the German 1.51 |
| Android (arm64 and x86-64) | early test: the launcher and the game run in the emulator, with touch gestures; on a phone not tried yet |

Supported executables, all version 1.51 of the Gold Edition:

| Version | `S2.EXE` sha256 | Config |
|---|---|---|
| German | `9af818e837b1b34db72fe2e055e54f111a5258465d347915835488ad73051392` | `config/s2_v151.json` |
| English (UK) | `38ad44d1d10313f5527771cdf7a11aab6cc7eaecc35e2753f3995f1fe9137613` | `config/s2_v151_en.json` |
| English (US), GOG | `2ca89f363618ff012e29d21d064e39f5b0980b63c93306941ff5232c2cf066d5` | `config/s2_v151_gog.json` |

Every feature works in all three, and the ReSettlered II pages follow the
game's language (German or English). Other versions need their own config
and address table, see [Adding a game version](#adding-a-game-version).

## Build

Requirements: GNU make (macOS's own 3.81 is enough), a C compiler (gcc or
clang) and SDL3 (the runtime library; headers are bundled in
`third_party/`). Python is not needed; it runs only the developer tools.

```
make GAME=/path/to/settlers2
make run GAME=/path/to/settlers2
```

`GAME` is the installed game directory with `S2.EXE`, `DATA/`, `GFX/` and so
on. The first `make` builds the recompiler (`recomp/`, in C with Capstone),
translates `S2.EXE` into `gen/` and compiles everything into
`build/resettlered`. A full build takes about 40 seconds on 14 cores
(`make -j`).

The binary holds the code of one `S2.EXE` and refuses to start with
another. To keep a build for a second version next to the first, give it
its own directories:

```
make -j GAME=/path/to/english/settlers2 GEN=gen/en BUILD=build/en
build/en/resettlered -g /path/to/english/settlers2
```

### Windows

Build in the UCRT64 shell of [MSYS2](https://www.msys2.org/), which
brings GNU make, gcc and SDL3:

```
pacman -S make diffutils git mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-sdl3 \
    mingw-w64-ucrt-x86_64-pkgconf
make -j GAME=/c/Games/Siedler2
build/resettlered.exe -g /c/Games/Siedler2
```

The build copies `SDL3.dll` next to `resettlered.exe`, so `build/` runs on
its own, outside MSYS2 too. `make soundfont` puts the SoundFont into
`build/soundfonts/`, where the program looks for it.

The GOG installer (unpacked with `innoextract`, for example) puts the
game's `SAVE` folder under `__support/save/SAVE`; ReSettlered II takes it
from there on the first start (see below). A GOG copy installed with
Heroic has no `SAVE` folder at all, because Heroic keeps it in its own
config folder. Choose the folder with `S2.EXE` all the same: ReSettlered
II then writes the one file the game cannot start without.

### macOS

With the Xcode command line tools (`xcode-select --install`) and
[Homebrew](https://brew.sh/):

```
brew install sdl3 pkgconf
make -j GAME=~/Games/Siedler2
build/resettlered -g ~/Games/Siedler2
```

On Apple Silicon this builds a native ARM64 program.
The Alt key is Option: Option+Enter switches to fullscreen. The window
draws at the display's full pixel count, so on a Retina screen 200% in
the resolution menu is the size the game would have at 100% elsewhere.

### Android (early test)

The launcher build also runs as an Android app, which translates the
game on the phone like the desktop launcher does. The CI puts
`ReSettlered2-<version>-android-arm64.apk` and `-android-x86_64.apk` into the nightly. Choose the game
folder in the app (copy it onto the phone first, into a folder of its
own such as `Download/S2GOLD`). A tap is a left click, holding still a
right click (so is a tap with two fingers), one finger scrolls the map
and two fingers zoom; back is Escape. Two buttons in the top right corner
set the speed and pause the game. To build it yourself, with Android Studio's SDK installed:
`tools/android.sh`. Details and what is still open:
[docs/android.md](docs/android.md).

## Running

```
build/resettlered -g /path/to/settlers2
```

| Option | Effect |
|---|---|
| `-g DIR` | game directory (default: current directory) |
| `--res WxH` | start in this resolution, e.g. `1920x1080` or `3440x1440`; the in-game menu offers modern widescreen sizes too |
| `--ui-scale P` | override the UI scale percentage (`100` to `300`) |
| `--map-scale P` | override the map scale percentage (`50` to `300`), independent of the UI |
| `--scroll-speed P` | right-drag map scrolling in percent; 100 is the original, 33 moves the map with the mouse |
| `--fullscreen`, `--window` | start in borderless fullscreen or in a window; Alt+Enter switches and the choice is remembered |
| `--music M` | `auto` (default), `fm`, `gm`, `ds` or `off`, see below; without it the choice under ReSettlered II, Settings counts |
| `--soundfont FILE` | General MIDI SoundFont (.sf2) for the music |
| `--fps` | show frame rates and times in the corner of the window (the same as "Show frame rate" under ReSettlered II, Settings); with `-v -v` the log gets the numbers once a second |
| `--nosound` | no sound effects and no music |
| `--wav FILE` | record sound effects to FILE and music to FILE.music.wav |
| `-v` | more log output; repeat for more (`-v -v -v`) |
| `--shots DIR` | where PrintScreen saves PNG screenshots (default: `Pictures/ReSettlered2`) |
| `--headless` | no window, for automated tests |
| `--script FILE` | timed input (mouse, clicks, keys, screenshots); format in `runtime/platform_sdl.c` |
| `--user-dir DIR` | data folder for saved games and settings instead of the platform's |
| `--ds-maps FILE` | copy the maps and the music of a Die Siedler DS cartridge image into the data folder and exit |
| `-- ARGS` | passed to the game as its command line |

Alt+Enter switches between a window and borderless fullscreen at the
desktop resolution. Alt+O opens the live ReSettlered II options overlay at any
time (also reachable from the in-game Options menu). PrintScreen saves a
screenshot to `Pictures/ReSettlered2/`.

### The launcher build

`make tcc` builds `build/resettlered-tcc`, the program releases will be
made from ([docs/launcher.md](docs/launcher.md)). It holds no code of the
game: it copies your game into the data folder, translates its `S2.EXE`
there and compiles the result when it starts.

```
build/resettlered-tcc
```

Started without `-g`, it opens the launcher window, in German or English
(the language button at the top lists both).
The first start asks for the folder Die Siedler II is installed in, offers
two ticks, the comfort patches (on) and the game patches (off), copies
the game into the data folder, takes the maps of a Die Siedler DS
cartridge image if you have one and translates `S2.EXE`. On Windows,
Linux and Android the bundled compiler (gcc on desktop, Termux clang/lld
on Android) then compiles the translated game into faster code, once per
version, after which the game runs as fast as a build with make
([The GCC module](docs/launcher.md#the-gcc-module)).
Afterwards the window looks like the game's main menu, on its own
picture: Play, Maps (DS maps, importing maps into the game's "Eigene"
list, opening that folder), Settings (fullscreen, scaling, music,
language, the frame rate overlay, how much the log records, the update
channel), Tools (another game folder, translating again, checking the
copy, opening the saved games, the data folder and the log, looking for
updates) and Patches (the same list as in the game). A button in the
bottom right corner opens a window with the other ReSettlered projects
(today [ReSettlered IV](https://github.com/fthomys/ReSettlered4), for Die
Siedler IV Gold). It hides while the game runs and
comes back when it ends; an error opens a window with the game's
message. `--install DIR` copies a folder in without the window.

### Saved games and settings

ReSettlered II only reads the game directory. Everything that changes lives
in the player's data folder: `~/.local/share/ReSettlered2/` on Linux,
`~/Library/Application Support/ReSettlered2/` on macOS,
`%APPDATA%\ReSettlered2\` on Windows (`--user-dir` picks another one).
A data folder named `ReSettlered` from before the II moves there on the
first start, while the new one is still empty (`runtime/userdata.c`):

| Path | What |
|---|---|
| `settings.ini` | the patches and settings of the ReSettlered II pages, fullscreen, zoom level |
| `s2_v151/SAVE/` | the German game's saved games, campaign progress and resolution |
| `s2_v151_en/`, `s2_v151_gog/` | the same for the English and GOG builds |
| `s2_v151/REMAP.DAT`, `HEAP.LOG`, `SYSTEM.LOG` | a colour table the game rebuilds at every start, and its error logs |
| `dsmaps/` | maps taken from Die Siedler DS (see below) |
| `dsmusic/` | the two music pieces of Die Siedler DS |
| `resettlered.log` | what happened at the last start, for bug reports; the start before is in `resettlered-previous.log` |
| `game/`, `gen/` | the launcher window's copy of the game and its translation of `S2.EXE` |

On the first start of a version, and at every start while it is empty,
its `SAVE` folder is filled from the game directory's (for GOG from
`__support/save/SAVE`), so saved games and campaign progress come along;
the game directory keeps its copy. When `SAVE\MISSION.DAT`, the campaign
progress, is still missing after that (a copy without a `SAVE` folder,
such as GOG's from Heroic), ReSettlered II writes it as a new game has
it; the game stops at start without it. Each version has its own folder:
whether saved games carry over between builds is not tested. Which paths
go there is set in the config (`user_data`).

### Sound and music

The game drives its sound card through Miles AIL drivers from `DRIVERS/`,
real-mode programs that the game's `SETSOUND.EXE` writes into `DIG.INI`
(sound effects) and `MDI.INI` (music).

Sound effects never run the driver: the runtime answers its interface
(`runtime/sound.c`) and plays the buffers the game mixes through SDL,
whichever card is configured.

Music has two synthesizers, chosen with `--music`, and the recorded music of
Die Siedler DS:

| `--music` | Music |
|---|---|
| `auto` | FM if `MDI.INI` names one of the FM drivers below, General MIDI otherwise |
| `fm` | FM; General MIDI when `MDI.INI` names a driver that is not recompiled |
| `gm` | General MIDI, whatever `MDI.INI` says |
| `ds` | the two pieces of Die Siedler DS, once `--ds-maps` took them from your cartridge image |
| `off` | none |

FM is the sound of the AdLib and Sound Blaster cards. The FM drivers
SBPRO2.MDI, SBPRO1.MDI, SBLASTER.MDI, ADLIB.MDI and OPL3.MDI are recompiled
together with the game, from the files in your `DRIVERS/`, and their writes
to the chip go to [Nuked OPL3](https://github.com/nukeykt/Nuked-OPL3), so the
instruments are the ones the game shipped with. The AdLib Gold driver
(ADLIBG.MDI) looks for the card's extra control chip, which is not modelled;
with it selected the music is General MIDI.

General MIDI goes to [TinySoundFont](https://github.com/schellingb/TinySoundFont)
and needs a SoundFont; FM needs none. No package comes with one. In the
launcher, Settings, SoundFont opens a window that downloads
[GeneralUser GS](https://www.schristiancollins.com/generaluser.php) 2.0.3
by S. Christian Collins (31 MB) or takes any `.sf2` of your own, and puts
it into `soundfonts/` in the data folder, in place of the one chosen
before; the same page says when there is none. The download comes from
this project's release `soundfont-generaluser-gs-2.0.3`, a copy of the
author's file with its license: the license allows the use in software
and asks for a copy rather than links to the author's own downloads. The
launcher checks its sha256 and saves the license text next to it.
`make soundfont` downloads GeneralUser
GS to `~/.local/share/soundfonts/`, and a `.sf2` there, in the game
directory or given with `--soundfont` works too. The game looks for
`--soundfont` and `S2R_SOUNDFONT` first, then the data folder's, the game
directory, `soundfonts/` next to the program and the system's places.
Without one, General MIDI music stays silent, or plays the music of Die
Siedler DS if it is in the data folder.

The DS version has two pieces of its own, recorded: one for the menus
(1:46) and one for the game (2:19). With `ds` the first plays in the menus
and the second in a game, each in a loop. The game's own music keeps
running unheard, so its music switch and "Midi Lautstärke" in the options
window work on the DS piece as they would on the game's music.

### Modern resolutions, dynamic sizing and independent UI scale

By default **Dynamic resolution** (under ReSettlered II, Settings) is on: mode
0x107 adapts to the live window's pixel size (or the active monitor's
resolution in fullscreen), preserving the window's aspect ratio with no
letterboxing on the sides and automatically picking a crisp UI scale for
HiDPI/Retina displays. Resizing the window, toggling fullscreen with
`Alt+Enter`, or moving the window to another monitor rebuilds the game screen,
marble border, toolbar and map live mid-match while keeping the camera on the
same spot. Optionen > "Bildschirm-Auflösung im Spiel" also lists the current
window or screen at 100%, 125%, 150%, 175%, 200%, 250% and 300% next to the
game's own 640×480, 800×600 and 1024×768; picking a classic 4:3 size turns
dynamic resolution off so the fixed choice is remembered. Sizes up to
6144×3840 are supported, covering 16:9, 16:10, 21:9, 32:9 ultrawide and 5K/6K
displays. `--res 1920x1080` starts in a fixed size for one run without
changing the saved choice.

Under ReSettlered II, Settings, **UI scale** and **Map scale** can be set
independently. When **Map scale** is set to a percentage (such as `100%` for
native window pixels) instead of "Match UI", the game keeps its windows,
frame, toolbar and pointer at the chosen UI scale while the main map view
renders into a separate high-resolution buffer and SDL3 composites the UI
over it. Both wheel zoom and sub-pixel smooth scrolling act on the GPU
map layer directly, clicks on the map translate back into high-resolution
map coordinates, and resizing the window or switching fullscreen updates the
high-resolution map buffer live without closing open dialogs.

The game has a fourth screen mode, 1280×1024, that it never offers. The
runtime gives that mode the chosen size and the game reads it from the
same place, so the map view uses the whole screen
(`patches/s2/resolution.c`). Two engine limits are lifted for large
sizes, both described in `config/s2_v151.json`: the landscape renderer's
per-line table gets room for 4608 lines, and the game heap and VRAM (32 MiB)
are sized for ultrawide and high-resolution compositing.

The frame around the map is a picture the game has in four sizes, from
640×480 to 1280×1024. For any other size `patches/s2/frame.c` builds
one from the 1024×768 picture: it keeps both halves and fills the gap with
copies of the border, cut where the marble pattern matches best.

### Zoom

The mouse wheel zooms the map from 100% to 600% around the pointer.
Windows, the frame and the pointer keep their size, clicks land where the
enlarged map shows them, and right-drag scrolling follows the mouse at any
zoom. The game renders the whole view at its own scale and the enlarged
part is cut from that, so 100% is the farthest out
(`patches/s2/zoom.c`). The level is remembered in `settings.ini`.
Observation windows keep the game's own scale and magnifier; over them the
wheel and the middle button leave the map alone.

### The ReSettlered II pages

The main options menu has a green "ReSettlered II" button that opens a page in
the game's own style (`patches/s2/options.c`), in the game's language, with
three buttons: Patches, Settings ("Einstellungen") and "Keys and mouse"
("Tastenbelegung", which lists the keys). "Zurück" goes back up one level.

During a match, the game's own in-game Options window ("Game menu", reachable
from the bottom toolbar) also carries a green "ReSettlered II" button right
above "End game", and Alt+O toggles the same menu directly. Both open a live
overlay (`runtime/overlay.c`) drawn with `runtime/ui.c` over the running game
in the game's language, with Settings, Patches and Keys tabs. Because it sits
above the game window, changing UI scale, dynamic resolution, map scale,
fullscreen, scaling, FPS display or comfort patches takes effect live behind
the overlay without leaving the match or closing the menu when the screen
rebuilds.

**Patches** lists every change to the game that can be switched. What is
not ticked plays as in the original. A sub-patch stands indented under its
patch and is grey while that one is off; a value (the speed of the
keyboard camera, the speed at start) is a button that steps through its
values. Every patch acts at once, in the running game too. Ticking a game
patch asks first (the game shows a page, the launcher a window): it
changes how the game plays, also in saved games loaded later, and a game
started without it may run into errors. The list is in
`runtime/patchlist.h`, which the launcher shows too.

| Group | Patch (English / German) | Default | What it does |
|---|---|---|---|
| Comfort / Komfort | Move the map with keys / Karte mit Tasten bewegen | on | arrow keys and W, A, S, D scroll smoothly while held |
| | Key scrolling speed / Tempo der Tasten | normal | slow, normal, fast |
| | Middle button drags the map / Mittlere Maustaste zieht Karte | on | drag the map with the middle button |
| | Right button grabs the map / Rechte Maustaste greift Karte | on | the map follows the mouse, as in today's games, while the pointer stays where the drag began; off, right-drag moves the camera the way the pointer goes, as in 1996 |
| | Wheel zoom / Mausrad-Zoom | on | zoom 100% to 600% with the wheel |
| | Activity window: pointer stays put / Aktionsfenster: Zeiger bleibt stehen | on | the pointer stays where it is when the activity window opens and closes; off, the game puts it on the window's first button and afterwards back on the clicked spot, as in 1996 |
| | Smooth scrolling / Weiches Scrollen | on | the game scrolls by whole pixels of its own; the map is shown shifted by the fraction the camera has beyond them, so it glides where a game pixel covers several screen pixels (phones, zoom) |
| | Figures walk smoothly / Figuren laufen flüssig | off | the game moves figures 7.5 times a second; each one is drawn between its place a step ago and its place now, so settlers, donkeys, ships and animals move evenly, one step behind the simulation (their legs still change picture once a step) |
| | Frame rate of the display / Bildrate wie der Bildschirm | on | the game draws in step with the display, at its refresh rate (or an even half, third, quarter of it when frames take too long); off, it keeps its steady 60 as in 1996 |
| | At most / Höchstens | as the display | the display's rate, or at most 60, 120, 144 or 240 frames a second (a phone's battery) |
| | Game speed up to 4x (V) / Spieltempo bis 4x (V) | on | V steps through 1x, 2x and 4x, and the speed is kept for the next start; off, V switches between 1x and 2x as in the original |
| | Speed at start / Tempo beim Start | 1x | 1x, 2x, 4x |
| | German texts: Geologe for Gelehrter / Geologe statt Gelehrter | on | the German game calls the geologist "Gelehrter"; the job and the buttons and help lines read "Geologe" instead (the campaign's letters keep their wording) |
| Game / Spiel | Seafaring in free games / Seefahrt im freien Spiel | off | the shipyard builds ships on maps with harbour sites; see below |
| | Generate harbour sites / Hafenplätze erzeugen | on | a new free game on a map without harbour sites gets them |
| Fixes / Fehlerbehebungen | Fix the ship transport / Seefahrt-Fehler beheben | off | faults of the game's ship transport (docs/game-notes.md, "Ship transport"), each a sub-patch, on while this is |
| | No empty ship trips / Keine leeren Schiffsfahrten | on | a ship's load is rounded up, at least one while there is stock and want; rounded down it was often nothing, and the same empty trip won again and again |
| | No harbour wants left standing / Kein hängender Hafenbedarf | on | a request deleted while still counted at a harbour is taken off there, so ships stop bringing carriers nobody waits for |
| | No crash when a harbour falls / Kein Absturz bei verlorenem Hafen | on | ships on their way to a destroyed harbour's anchorage are reset like the transport ships, instead of reading its freed record |
| Cheats | Roman campaign: all chapters open / Römische Kampagne: alle Kapitel frei | off | the chapter chooser offers all ten chapters as if the campaign were finished; `SAVEMISSION.DAT` (the real progress) is not touched, so switched off the chooser shows it again |
| | World campaign: all lands open / Welt-Kampagne: alle Länder frei | off | every land of the world map may be played, not only won ones and their neighbours; `SAVEMISSION2.DAT` is not touched |

On a phone the page leaves out what needs a keyboard or a mouse, and
calls the rest by its touch name ("Finger grabs the map", "Zoom with two
fingers").

**Settings** holds what changes no game: fullscreen (same as Alt+Enter),
scaling (sharp pixels or smooth), music (after a restart: automatic, FM,
General MIDI, off), the Discord status (on by default; see below) and
"Show frame rate". A phone shows only scaling, music and "Show frame
rate". The game's speed stays the same at any frame rate (the patch
"Frame rate of the display" above).

"Show frame rate" (`runtime/framestats.c`, or `--fps`) puts three lines in
the top left corner, renewed once a second: how many frames the game
makes and how long it works on one and on turning its palette picture into
colours (the worst frame of the second in brackets); how often the screen
is presented against the display's refresh rate, with a new picture or the
old one again; and how long uploading the picture takes, with the longest
gap between two presents. It is there to find where a frame's time goes.

The texts are in one file
per language, `patches/s2/lang_en.c` and `lang_de.c`; a text a language
lacks shows in English. The game's language comes from the build (the
German one starts in German) or from its command line, `-- DT` or
`-- ENG` after the other options. That works only with the game's texts
for that language in `DATA/TXT/` (`*.GER`, `*.ENG`): the English (UK)
installation has both, the German and the GOG ones only their own. Game speed uses the factor the game
already has (`patches/s2/speed.c`), and the map shows the game's own marker
while it is above 1x. The original scrolls 96
pixels per arrow key press; with "Move the map with keys" on, the arrows
and W, A, S, D scroll smoothly instead and S no longer reaches the game
(`patches/s2/camera.c`).

### Discord status

While Discord runs on the same computer, it shows under the player's name
what they play: "In the main menu", or the kind of game ("Free game",
"Roman campaign") with the map's title and the time since the game
started or was loaded, in the game's language. ReSettlered II talks to the
Discord client over its local socket, on Windows its named pipe
(`runtime/discord.c`), without Discord's SDK; the Flatpak and Snap
versions of Discord work too. Without
Discord nothing happens, and switching "Discord status" off under
ReSettlered II, Settings takes ReSettlered II out of Discord at once. The picture next
to it is the ReSettlered II logo, `assets/logo.png`, uploaded as the art asset
"logo" of the ReSettlered II application in Discord's developer portal;
resting the pointer on it shows "Static recompilation of The Settlers II"
in the game's language. The name above the status ("Playing ...") is the
application's name in the developer portal, not set by the program.

### Seafaring in free games

The game has harbours, ships and expeditions, but only in a few chapters
of the Roman campaign: only those maps mark harbour sites, the ship
pictures are loaded only there, and only there does the shipyard have its
button to switch from boats to ships. `patches/s2/seafaring.c` always
loads the ship pictures, since a saved game may hold ships. The patch
"Seafaring in free games" (off by default) gives the shipyard that button
on any map with harbour sites, so maps that bring their own sites work in
free games. Its sub-patch "Generate harbour sites" gives a free game on a
map without sites some, when its map is loaded or, ticked during a game,
right away, where the campaign
maps have theirs: castle sites whose neighbours are land, with open sea
two steps away, at least 10 nodes apart and at most 32. Maps without such coast (Afrika, Grönland, several
of the Mission CD maps) get none.

### ReSettlered II maps

Maps that come with ReSettlered II live in `maps/` (see
[maps/README.md](maps/README.md)); `make` copies them next to the
program. The free game's map chooser has a fourth button, "ReSettlered",
next to the game's "Eigene", "Alte" and "Neue" (`patches/s2/maps.c`).
The first map there is Korobo, 196×220 with 7 players and its own
harbour sites.

### Maps from Die Siedler DS

The Nintendo DS version brings 107 maps for the free game that no PC
version has, in the PC format. With a cartridge image of your own
(`.nds`), `--ds-maps` copies them into `dsmaps/` in the data folder and
exits, and the map chooser gets a fifth button, "Siedler DS" ("Settlers
DS" in the English game), that lists them:

```
build/resettlered --ds-maps ~/Games/settlers-ds.nds
```

The two music pieces of the DS version come along into `dsmusic/` (see
the music above). It reads the image without changing it, gives the one map with a name too
long for DOS a shorter one (`4FUERSTEN.SWD` becomes `4FUERSTN.SWD`),
repairs one map header that gives the wrong width and writes a map that
is on the cartridge twice only once, so 106 maps arrive. With
`--user-dir` they go into that folder's `dsmaps/`. The maps are the
cartridge owner's, and none of them is in the repository. None of them has harbour sites; with "Seafaring in free
games" on, most get some. Only the European cartridge (AUZP) has been
tried.

### Mods

A mod is C code in `mods/<name>/` that `make` links into the game. It can
replace any recompiled game function or wrap it with code that runs before
and after. [mods/README.md](mods/README.md) describes the interface;
`examples/mods/video-log` is a small mod to start from. Fixes that come
with the recompiler, such as the frame for modern resolutions, use the same
interface and live in `patches/s2/`, with the game addresses they need in
one table per version (`patches/s2/v151_de/addr.h`, `v151_en/addr.h`,
`v151_gog/addr.h`).

## How it works

The full description is in [docs/architecture.md](docs/architecture.md);
[docs/](docs/README.md) also covers development, the game's internals and
porting.

`recomp/le.c` loads the Linear Executable and applies its relocations. Every
absolute pointer in the binary is listed there, which is what makes finding
all code reliable: function pointers, vtables and jump tables all show up as
relocations. `recomp/an.c` follows the code from the entry point and those
pointers, and `recomp/codegen.c` writes one C function per guest function.
Registers and flags live in a global `cpu` struct; flags are only computed
where a later instruction reads them.

Guest memory is one 4 GiB reservation at a fixed host address, so a guest
pointer is an offset into it. The runtime (`runtime/`) implements the
services the game calls:

| File | Replaces |
|---|---|
| `dos.c` | DOS (`int 21h`): files map case-insensitively to the game directory, plus directories that come with ReSettlered II (`maps/`) and the data folder |
| `dpmi.c` | DOS/4GW and DPMI (`int 31h`): selectors, memory, interrupt vectors |
| `video.c` | VGA and VESA BIOS (`int 10h`), palette ports, retrace |
| `input.c` | keyboard controller and mouse driver (`int 33h`) |
| `irq.c` | timer chip and interrupt controller |
| `sound.c`, `music.c` | Miles AIL sound and music drivers (`int 66h`) |
| `opl.c` | the OPL FM chip the recompiled FM drivers program |
| `platform_sdl.c` | window, presentation, input capture |

The game's own timer and keyboard interrupt handlers run on the game thread
at loop back-edges, so game code never runs on two threads at once.

The FM music drivers are 16-bit real-mode code. The recompiler translates them
the same way, with segment-based addressing (`runtime/rm.h`), and the runtime
calls them with the registers of the game's `int 66h` requests.

## Adding a game version

A build of the game from the same sources (another language, for example)
needs a config and an address table. `tools/addrmap.py` finds the
addresses of the German 1.51 in the other executable and checks each one
against the bytes at both places; the English and GOG configs and tables
were made that way. The steps are in
[docs/development.md](docs/development.md#supporting-another-game-version).

## Third-party code

| Directory | What | License |
|---|---|---|
| `third_party/SDL3/include` | SDL3 3.4.22 headers | zlib |
| `third_party/tsf` | TinySoundFont | MIT |
| `third_party/nuked-opl3` | Nuked OPL3 1.8 | LGPL 2.1 or later |
| `third_party/capstone` | Capstone 5.0.9, the x86 part: the recompiler's disassembler | BSD 3-clause; the X86 tables from LLVM under `LICENSE_LLVM.TXT` |
| `third_party/tinycc` | TinyCC (libtcc), compiles the game code in the launcher build | LGPL 2.1 or later; parts MIT (`RELICENSING`) |
| `third_party/unifrakturcook` | UnifrakturCook, the typeface of the logo (`tools/logo.py`) and of the launcher window's title | SIL Open Font License 1.1 |
| `third_party/alegreyasans` | Alegreya Sans, the launcher window's text (Google Fonts, commit 3fc01a2) | SIL Open Font License 1.1 |
| `third_party/cinzel` | Cinzel Black, the II of the logo and of the launcher window's title (weight 900 of Google Fonts' variable Cinzel, commit 45071f0) | SIL Open Font License 1.1 |
| `third_party/stb` | stb_truetype 1.28, renders the launcher window's fonts (commit 6b5799b) | public domain (or MIT) |

The logo in `assets/` (a gold blackletter R with a Roman II, drawn by `tools/logo.py`) is
the project's own and under its license; it takes the style of the
game's title lettering, not the lettering itself.

## License

ReSettlered II is free software under the GNU General Public License,
version 3 or (at your option) any later version; see [LICENSE](LICENSE).
The third-party code above keeps its own license. The game is not part of
this project: its files, and a build made from them, stay under Blue
Byte's copyright, so never share `gen/`, `build/` or a program `make
GAME=...` built. The packages for players are made from the launcher
program (`make tcc`), which holds no game code.

## AI disclosure

Most of this project was written by AI. Claude (Anthropic), working in
Claude Code, wrote the bulk of the recompiler, the runtime, the patches and
the documentation. The maintainer set the goals, tested the game and
decided what went in. `CLAUDE.md` and `.claude/memory/` are the notes
Claude works from in this repository.
