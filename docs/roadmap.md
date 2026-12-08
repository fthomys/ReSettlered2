# Roadmap

What is open, roughly in the order the owner asked for it.

## Requested

- **Scale** and **borderless fullscreen**: done. The resolution menu offers
  the screen at 100% to 300%, scaled with SDL's pixel art mode;
  `--fullscreen`/`--window`, Alt+Enter remembered in `settings.ini`.
- **Camera zoom**: done, 100% to 600% with the wheel, map only.
- **Name and main menu line**: done. The project is called ReSettlered II;
  `patches/s2/name.c` adds "ReSettlered II - Linux x86-64 - <git
  revision>" flush left above the copyright line of the main menu. Binary
  `build/resettlered`, settings and saved games in the player's data
  folder (`~/.local/share/ReSettlered2/` on Linux).
- **ReSettlered II pages**: done. Options has a "ReSettlered II" button that
  opens a page in the game's style with Patches, Einstellungen and the key
  overview (`patches/s2/options.c`, `menu.c`). Owner's decision of
  2026-12-06: Patches lists every switchable change to the game, what is
  not ticked plays as the original; comfort patches (on by default, act at
  once) and game patches (off by default; at first from the next game, since
  the same day at once after a confirmation), sub-patches
  indented and grey while their parent is off, values as sub-entries. The
  base the game needs (frame, resolutions, name, map buttons) is not
  listed. Einstellungen has fullscreen, scaling, music and Discord. The
  launcher shows the same list (`runtime/patchlist.h`) and asks for the
  two groups at the first start. A phone leaves out what needs a keyboard
  or mouse, and Discord.
- **Game speed**: done, 1x/2x/4x with V or on the page (`speed.c`).
- **Camera**: done, smooth scrolling with the arrows and W, A, S, D, and
  dragging with the middle button (`camera.c`).
- **Observation window zoom (bug)**: fixed. The observation window
  ("Beobachtungsfenster") is another map view, which `zoom.c` enlarged on
  top of the game's own magnification. Only the game window's map view is
  zoomed now (`tests/scripts/observation-window.txt`).
- **Other game versions**: done. The English (UK) 1.51 and GOG's English
  (US) 1.51 run with every feature (`config/s2_v151_en.json`,
  `s2_v151_gog.json`). The patches are shared (`patches/s2/`) and take
  their addresses from one table per version; `tools/addrmap.py` made the
  English and GOG tables from the German one. Builds for each version
  live side by side (`GEN=gen/en BUILD=build/en`), and a binary refuses
  another version's game directory.
- **German and English texts**: done. The ReSettlered II pages and the added
  resolution buttons follow the game's language (`LANGUAGE` in the
  address table), from one UTF-8 file per language (`patches/s2/lang_de.c`,
  `lang_en.c`), with English as the fallback.
- **Ships and harbours in free games**: the game patch "Seefahrt im freien
  Spiel" (off by default; `seafaring.c`). The ship pictures are always
  loaded; with the patch the shipyard's ships/boats button shows on maps
  with harbour sites, and its sub-patch "Hafenplätze erzeugen" gives a new
  free game generated harbour sites. Tested headless: sites appear and the harbour
  is offered at one. Not yet tested in play: building a harbour and ships,
  ships sailing between harbours, expeditions; the owner plays that.
- **ReSettlered II maps**: done. `maps/` holds maps that come with
  ReSettlered II (Korobo by the owner, 7 players, with harbour sites), and
  the map chooser lists them under a "ReSettlered" button (`maps.c`).
- **Maps from Die Siedler DS**: done. `--ds-maps` copies the 107
  free-game maps of the DS version (106 different ones, PC format, none
  in any PC version) from the player's cartridge image into the data
  folder, with 8.3 names and repaired headers; the map chooser lists them
  under "Siedler DS" (`maps.c`). Tested headless on all three versions
  with a European cartridge (AUZP); other regions are untried.
- **Saves and settings outside the game folder**: done. The game
  directory is only read; saved games, the game's settings and the files
  it rebuilds live in the player's data folder (SDL's pref path, a folder
  per version, `runtime/userdata.c`, config `user_data`), filled from the
  game's `SAVE` (or GOG's `__support/save/SAVE`) while it is new or
  empty. Empty counts too since issue #15: the launcher's button for the
  saved games had created the folder before the first start, and the
  game stopped at every start without `MISSION.DAT`. A copy with no
  `SAVE` folder at all (GOG's from Heroic) gets `MISSION.DAT` with its
  initial content from the config (`user_data` `save_defaults`).
- **Gameplay mods** that can be switched on on the ReSettlered II page; the
  original rules stay the default.
- **Fixes for known bugs of 1.51**: the config's `fixes` swap bytes of
  the game before the recompile. First one: the message window read far
  past a table for a "none" index (see [game-notes.md](game-notes.md#bugs-of-the-game)),
  which crashed ReSettlered II after a geologist's report. Since
  2026-12-08 in the English and GOG configs too (EN 0x466692, GOG
  0x4661da, old byte b7 checked in both); not yet seen in play there.
  Second one, from a player's crash report (2026-12-08): the GOG build's
  productivity window writes through bar pointers it never set, in the
  Roman campaign (`prodfix.c`, always on). The Gold builds had that
  fixed by Blue Byte. Open: the other differences of the GOG build
  (58 places) may hold more fixes it lacks.
- **All chapters of the Roman campaign** (owner 2026-12-06): done, the
  cheat "Römische Kampagne: alle Kapitel frei" in a new group "Cheats"
  (off by default, asks nothing; `unlock.c`). Tested in DE, EN and GOG:
  the chooser offers all ten chapters, chapter X starts, `MISSION.DAT`
  stays as it was. The world campaign got the same, "Welt-Kampagne:
  alle Länder frei": every land lit on the world map, Australia starts.
- **Text fix "Geologe"**: done (1.1.2), the comfort patch "Geologe statt
  Gelehrter" (on by default, `geologist.c`): the job in `NAMES.GER` and
  "Gelehrten rufen", "Briefe der Gelehrten" in `ONGAME.GER` read
  "Geologe(n)". The campaign's letters keep "Gelehrte", which there
  sometimes means scholars.
- **Pointer jump at the activity window** (GitHub issue #18): done
  (2026-12-08), the comfort patch "Aktionsfenster: Zeiger bleibt
  stehen" (on by default, not on phones; `pointer.c`). The game moves
  its pointer onto the window's first button and back when it closes.
  The owner tried it in the German game; English and GOG build but were
  not played.
- **Seafaring fixes**: the five faults in the ship transport found in the
  code ([game-notes.md](game-notes.md#ship-transport)). Three done
  (2026-12-06) as sub-patches of "Seefahrt-Fehler beheben" in the group
  "Fehlerbehebungen", off by default, asking first: empty trips (load
  share), harbour wants left standing, the anchorage after a harbour
  falls. Open: over-shipping (cargo at sea and the target's stock not
  counted, soldiers counted for all five ranks) and the two route leaks
  (routes not freed at 0x4411ea and 0x4412de; owner 2026-12-07: next, as
  a fourth sub-patch, with a long test in play).
  Not yet tried in a game with harbours; the patch list in the game
  scrolls with Hoch/Runter.
- **Smoother picture** (owner 2026-12-06, first priority): the game
  feels jerky next to Return to the Roots, on the phone too. Plan:
  measure frame times (done: "Show frame rate", `framestats.c`); the game
  in step with the display at its refresh rate (done, patch
  "Bildrate wie der Bildschirm" with its limit `max_fps`,
  239 frames at 240 Hz); scrolling by fractions of a pixel (done, patch
  "Weiches Scrollen", `video_frame_shift`); figures moved between
  simulation steps (built: patch "Figuren laufen flüssig", `motion.c`;
  not yet seen with walking figures, the test scripts cannot lay a road);
  convert and upload less per frame. Return to the Roots is GPL: ideas
  only, no code. On Windows at 1920x1080 a frame takes about 2.5 ms of
  work; the phone is still to be measured.
- **Discord presence**: done for Linux and Windows, on macOS tried only
  against the stand-in (application ID
  1578418827870347360). The Discord client's local socket, no SDK (the
  owner chose that: the SDKs are closed source and add nothing for a
  status line). Shows the main menu, or free game, Roman campaign or
  campaign with the map's title and the time since the game started or
  was loaded, in the game's language; on by default, switched off on the
  ReSettlered II page (owner's choice). Tested against a stand-in socket on
  all three versions; with the real Discord the owner checks it, and the
  campaign and loaded games are not tried yet. On Windows it uses the
  named pipe `\\.\pipe\discord-ipc-N`; the real Discord accepted the
  handshake there. A frame that announces more than 64 KiB, or whose
  rest does not come within 3 seconds after it began, drops the
  connection, which is tried again 20 seconds later; tested on Linux
  with a stand-in that stops halfway through a frame. Next: statistics
  that change during play. Not the speed.
- **Logo and icon**: done. Our own logo, a gold blackletter R with a
  Roman II (the owner chose a large II in Roman capitals, Cinzel, over the
  R's lower right leg, gold with a thinner outline) in the style of the
  game's title (the owner asked for that lettering; the
  game's own belongs to Blue Byte), drawn by `tools/logo.py` in
  UnifrakturCook (OFL). It is the window and task bar icon, built into the
  program, and Discord's picture once uploaded as the art asset "logo". On
  Wayland the task bar shows it where the compositor has the toplevel
  icon protocol (KDE); GNOME needs a `.desktop` file, which the AppImage
  brings (`packaging/linux/resettlered2.desktop`, matched by the app id
  `resettlered` both windows give).
- **Dynamic resolution, UI scale and widescreen**: done. Under ReSettlered II,
  Settings, `dynamic_res` (on by default on fresh setups; defaults off on
  upgrade when a saved resolution already exists) adapts mode 0x107 to the
  live SDL
  window pixel size (or active monitor in fullscreen) both on match entry and
  live mid-match (`video_set_custom_mode_cb`, `platform_output_size`,
  `resolution_live_resize` via `present.c`), rebuilding the screen, marble
  border, toolbar and map to match the window aspect ratio with no
  letterboxing while preserving the camera position (`zoom_save_camera`), and
  refreshing the resolution menu when moved between displays. Windows and
  menus can also scale independently of the map (`ui_scale` and `map_scale`,
  plus `--ui-scale` and `--map-scale`): `zoom.c` renders the main map view
  into a separate high-resolution guest bitmap sized to the live window output
  and SDL3 composites the transparent UI over it
  (`video_frame_map`, `platform_frame_map`). Resolution limits are raised to
  6144x3840 (32 MiB VRAM) for ultrawide and 5K/6K monitors, and windowed mode
  opens in the display's widescreen aspect ratio
  (`tests/scripts/ui-scale.txt`, `tests/scripts/dynamic-res.txt`).
- **Launcher** (owner, 2026-12-05): one program per
  system that takes the player's game files and an optional DS
  cartridge, translates `S2.EXE` with a built-in recompiler and TinyCC
  and starts the game; no make, Python or MSYS2 for players. In
  progress, plan and state in [launcher.md](launcher.md).
- **Camera drag**: done. The comfort patch "Rechte Maustaste greift Karte"
  picks between grabbing the map (on by default) and the original camera
  direction
  (setting `drag_board`, `camera.c`, `zoom.c`). The game's right-drag
  moved unevenly on diagonals in Windows fullscreen: SDL scales relative
  motion to the frame, and each event's fraction was rounded away on its
  own axis; the fractions now carry over (`platform_sdl.c`). To confirm
  on Windows. Grabbing the map captures the pointer as well since
  2026-12-08: before, the hidden host pointer could reach the screen
  edge, which ended the grab without a sign, and the game's pointer
  jumped to it after the release.
- **Map editor** (planned, after the updates): translating `S2EDIT.EXE`
  as well, so the launcher can start the editor from its tools page.
- **The unofficial patch** (later): making the community's unofficial
  patch for the game work too.
- **Game heap at 2560x1440**: on Windows the game ran out of heap
  ("HEAP: Out of memory") right after switching the display to
  2560x1440 for a game, although `HEAP_MAX_SIZE` is sized for 3840x2160
  (`runtime/main.c`). A second try ended with a memory fault in the
  game's banked screen fill (0x49e95e) with a negative length. Cause,
  found from that: `gen/funcs.h` declared `video_custom_w/h` without
  `RT_DATA`, so TinyCC on Windows read the import entry's address as the
  custom size (only mode 0x107 reads them). Fixed in the recompiler; to
  confirm on Windows. The same steps on Linux (menu, resolution, free
  game or the first Roman chapter, with sound) use 14.5 MB of the
  133 MB heap at most, with the 64-bit and the 80-bit x87 registers
  alike, so it is something of the Windows build. To find it: the log
  at "detailed" names every large request (`patches/s2/heap.c`), and
  the launcher copies the game's `HEAP.LOG` into `resettlered.log`
  after a heap error.
- **Updates**: built (`runtime/update.c`, docs/launcher.md step 6). The
  launcher looks for a newer version on GitHub at every start and offers
  it on its main page; channels: the releases (default), the nightly
  pre-release of `main`, or off. Windows runs the installer silently,
  Linux replaces the AppImage, macOS the app. Tested on Windows against a
  stand-in; the first real test is the next nightly.
- **Windows build**: done, with MSYS2 UCRT64 (gcc and SDL3 from
  pacman). Tested on Windows 11 with the German 1.51: the
  test scripts, sound, a custom resolution, a window and Discord. The
  English and GOG builds are not tried on Windows yet. It is a GUI
  program (SDL3's pkg-config adds `-mwindows`), so started from a
  shortcut it has no console; the log goes to `resettlered.log` in the
  data folder and fatal errors open a message box (not tried on
  Windows yet).
- **macOS build**: done, native ARM64 with Homebrew's SDL3 and the system
  clang. Tested on an M4 with macOS 27 and the German 1.51: the test
  scripts, sound, Discord through the stand-in, played in a window on a Retina
  display. Not tried yet: the English and GOG builds, fullscreen, the real
  Discord client, an Intel Mac. There is no `.app` bundle; the program
  runs from `build/` like on Linux (see [porting.md](porting.md)).

## Known gaps

- C++ exceptions that unwind into a `catch` block are not supported. The
  only known case is the game running out of heap, which the large
  `HEAP_MAX_SIZE` avoids.
- The AdLib Gold music driver (ADLIBG.MDI) is not recompiled: it needs the
  card's control chip. That setting plays General MIDI instead.
- Split screen (`msk*_2l`, `msk*_2r` masks) at custom resolutions is
  untested.
- The map editor (`S2EDIT.EXE`) is not supported yet (see Map editor
  above).
- The launcher's first start in a small window (800x600): the last line
  under "Spiel-Patches einschalten" runs under the two buttons at the
  foot (seen 2026-12-06; owner 2026-12-07: later).
