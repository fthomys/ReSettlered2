# Roadmap

What is planned, as a checklist: `[x]` done, `[ ]` open. The owner decides
the order; the current section comes first. Tick a box in the commit that
finishes it, and add what a commit leaves open. What each release brought
is in [CHANGELOG.md](../CHANGELOG.md).

## Now: checks on real machines

- [ ] Windows: right-drag in a window and in fullscreen keeps the pointer
      still during a long grab, the map does not stop at the screen edge,
      and the pointer does not jump after the release
- [ ] Windows: the installer from the CI picks its language, shows the dark
      pictures, installs over an old ReSettlered install and asks about the
      data folder when uninstalling
- [ ] Windows: the data folder `%APPDATA%\ReSettlered` moves to
      `ReSettlered2` on the first start
- [ ] Windows: the English build; the launcher's settings page reacting at
      once
- [ ] Windows: portable mode with the zip (#23): a `portable` folder beside
      the program, on a drive with another letter the next time
- [ ] Discord: the hover text on the logo with the real client; the
      campaign and loaded games
- [ ] Updates against a real release, on Windows, Linux and macOS
- [ ] English: confirm `FN_WINDOW_RUN` (`00486b50`) with `tools/addrmap.py`
      and run the test scripts on it
- [ ] English and GOG: the activity window patch and the message window fix
      seen in play
- [ ] "Activity window: autofocus" seen in play (the test script
      shows it headless, on all three versions)
- [ ] "Shuffle the music" heard in a game, with FM and General MIDI and
      on a phone (#22; headless only the song changes in the log)
- [ ] English: `--res` is ignored (the build is older than dynamic
      resolution)
- [ ] Game heap at 2560x1440 on Windows: the `RT_DATA` fix confirmed (the
      log at "detailed" names every large request, and the launcher copies
      `HEAP.LOG` after a heap error)

## Smoother picture

- [x] Frame times in the window ("Show frame rate", `--fps`)
- [x] Drawing at the display's refresh rate, with a limit
- [x] Scrolling by fractions of a pixel
- [x] Figures drawn between simulation steps (`motion.c`, off by default)
- [ ] Figures walking smoothly seen in a game (the test scripts cannot lay
      a road)
- [ ] Less colour conversion and upload per frame
- [ ] Frame times on a phone

## Seafaring

- [x] Harbours and ships in free games, with generated harbour sites
- [x] Fixes: empty trips, harbour wants left standing, the anchorage after a
      harbour falls ([game-notes.md](game-notes.md#ship-transport))
- [ ] Building a harbour and ships, sailing between harbours and
      expeditions, played through
- [ ] Fix: over-shipping (cargo at sea and the target's stock not counted,
      soldiers counted for all five ranks)
- [ ] Fix: the two route leaks (0x4411ea, 0x4412de), as a fourth sub-patch
      with a long test in play

## Android

- [x] The launcher app with touch gestures, folder import, back and pause
- [x] The game module built with Termux clang and lld on the device
- [x] Speed and Pause buttons; menus centred with blurred sides
- [x] The game on arm64 devices (Galaxy S26 Ultra, Galaxy Tab S11)
- [x] A [data folder](android.md#data-folder) in shared storage, chosen at the first start, with the app's data moved there, or kept in the app after a warning
- [ ] The data folder on Android 10 (storage permission) and on an SD card
- [x] The `.nds` import through the picker on a phone
- [ ] Tapping with two fingers (adb cannot)
- [ ] Sharing the log from the launcher (today a file manager opens it in the data folder)
- [x] The picker's copy of the game folder removed after the import
- [ ] Roads built by dragging a finger
- [ ] A magnifier under a held finger, a ring menu on building sites
- [ ] Larger touch buttons in place of the game's bottom bar, larger game
      windows

## Launcher and packages

- [x] First start, translation, the game as a process of its own
- [x] Windows installer and zip, macOS DMG, Linux AppImage and tar.gz,
      Android APKs, built by the CI
- [x] Updates from GitHub, checked against the sha256 GitHub lists
- [x] The gcc module on Windows and Linux
- [x] The DMG on a Mac with Apple Silicon
- [ ] The Intel DMG on an Intel Mac, then into releases (remove the `rm`
      in the release job)
- [x] RecompLauncher: setup, settings, saved games and direct start
      ([launcher.md](launcher.md#recomplauncher)) (#28)
- [ ] RecompLauncher with a real release on Windows, Linux and the Steam
      Deck; saved games shared with a phone
- [ ] GOG's offline installer as a source, as in ReSettlered IV
- [ ] A compiler for the game module on macOS
- [ ] The first start in a small window: the last line under "Turn on the
      game patches" runs under the buttons
- [ ] Listing and removing imported maps; opening and backing up saved
      games; an about page with the licenses
- [ ] `make` without `GAME` builds the launcher program; the build with
      linked-in `gen/` becomes a developer target

## The game

- [x] German, English (UK) and GOG 1.51
- [x] Modern resolutions, UI and map scale, wheel zoom
- [x] Patches page, live overlay, Discord status, DS maps and music
- [x] Cheats: all chapters of the Roman campaign, all lands of the world
      campaign
- [ ] The Smacker videos (intro, credits) with a player, and `--install`
      copying `VIDEO`
- [ ] The map editor: translating `S2EDIT.EXE`, started from the launcher's
      Tools page
- [ ] The community's unofficial patch
- [ ] Discord: statistics that change during play
- [ ] The other differences of the GOG build (58 places) checked for fixes
      it lacks

## Known gaps

- [ ] C++ exceptions that unwind into a `catch` block are not supported.
      The only known case is the game running out of heap, which the large
      `HEAP_MAX_SIZE` avoids.
- [ ] The AdLib Gold music driver (ADLIBG.MDI) is not recompiled: it needs
      the card's control chip. That setting plays General MIDI.
- [ ] Split screen at custom resolutions seen in play (headless only:
      `split-screen-scale.txt`).
