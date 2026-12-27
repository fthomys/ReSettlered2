# Changelog

What changed for players in each release, built from the commits between
the release tags. The packages are on the
[releases page](https://github.com/fthomys/ReSettlered2/releases).

## v1.5.0 (2026-12-27)

- ReSettlered II works with
  [RecompLauncher](https://recomplauncher.com/game/resettlered2). Choose
  your game folder in its **Easy Setup**, and **Play** starts the game
  without our launcher window. The settings, all patches and the backups of
  your saved games are on the game's page there, and RecompLauncher installs
  the updates. This is new and has not been tried inside RecompLauncher
  itself yet, so please report what goes wrong (#28).
- If you have played through RecompLauncher before, copy the `s2_v151…`
  folders from your
  [data folder](https://github.com/fthomys/ReSettlered2#where-your-saves-logs-and-settings-are)
  into `recompdata/` once. The game keeps its saves there now.
- A game folder with files missing is no longer taken without a word. On
  Android the app then closed at the start of a match. The launcher checks
  the folder when you choose it and the copy before **Play**, and names the
  missing files. If you see that message, copy the whole game folder onto
  your device again and choose it under **Tools**, **Change game folder…**
  (#29).
- If the game gives up with an error on Android, the app shows the error
  before it closes.
- Android copies only the game's own files and leaves out the 279 MB CD
  image in GOG's folder.
- On Linux both driver folders of the Polish edition, `DRIVERS` and
  `Drivers`, are copied.
- Maps you added yourself stay when you choose the game folder again.

## v1.4.2 (2026-12-16)

- A tablet held upright shows "Turn your tablet" instead of the launcher or
  the game, and the game pauses until you turn it. If the screen does not
  turn with it, switch on auto-rotate.

## v1.4.1 (2026-12-16)

- The Android app starts on large tablets, such as the Galaxy Tab S10,
  instead of stopping with "cannot prepare the launcher's fonts".
- On tablets with Android 16 and later the app stays in landscape. Held
  upright, the tablet shows it as a landscape picture in the middle of the
  screen; turned, the picture fills it.

## v1.4.0 (2026-12-16)

- Android keeps your saved games, settings and log in a folder you choose
  at the first start, `Documents/ReSettlered2` by default, so a file
  manager or a computer over USB reaches them. Android asks once for access
  to all files for it. What the app saved so far moves there; **Keep in
  the app…** leaves everything inside the app instead, and **Tools**,
  **Change data folder…** changes it later.
- The German texts address you with "du".

## v1.3.2 (2026-12-16)

- The launcher's main page has a **Join Discord** button above GitHub. It
  opens the project's [Discord server](https://discord.gg/8hA4rgVzBG).
- With "Map scale" set apart from the UI scale, the map no longer shows
  through the black edges of buttons or through open windows, and it
  darkens during a pause as in the original.

## v1.3.1 (2026-12-14)

- Portable mode for the Windows zip and the Linux `.tar.gz`: make a folder
  named `portable` beside the program, and saved games, settings, logs, the
  copy of the game and screenshots all stay in it (#23).
- With "Map scale" set apart from the UI scale, roads you build, upgrade or
  remove now show on the map, and so do lifted fog of war and moved borders
  (#16).

## v1.3.0 (2026-12-11)

- GOG's editions of 1.51 are the supported ones: German, French, Polish and
  English (US). The README and the launcher's messages name them.
- The report on an unknown `S2.EXE` (the **Copy the report** button and
  `unknown-exe.txt`) is gone. A file the launcher does not know is refused
  with a message that names these editions.

## v1.2.11 (2026-12-11)

- A second English (UK) 1.51 `S2.EXE` is accepted (sha256 `04cfb8d4...`),
  from a Polish GOG copy. It matches the known English file except for one
  page of code that holds the string width function. The patches only call
  that function. This build has not been run yet (#25).

## v1.2.10 (2026-12-11)

- A second German 1.51 `S2.EXE` is accepted (sha256 `d63dc9bb...`). It
  matches the known German file except for one page of data, and no address
  of the patches lies in that page (#24).
- The report on an unknown `S2.EXE` holds a second hash per page, made
  without the bytes the loader replaces when it starts the game. A page
  that differs only in those bytes is the same page in memory (#24).

## v1.2.9 (2026-12-11)

- An `S2.EXE` the launcher does not know is refused with a **Copy the
  report** button. The report (sizes, header fields and hashes, nothing of
  the game) goes into a new issue, so the version can be looked at without
  sharing the file. It is also saved as `unknown-exe.txt` in the data
  folder (#24).

## v1.2.8 (2026-12-10)

- New comfort patch "Activity window: autofocus", on by default: after a
  click on another spot of the land, the activity window names the building
  under the pointer at once, without a click into the window first (#21).
- New comfort patch "Shuffle the music", off by default: the 14 MIDI songs
  take turns in random order, each one once before any comes again. "Plays
  per song" sets how often a song runs before the next, 1 to 3 times (#22).
- `LEGAL.md` calls ReSettlered II a fan project.

## v1.2.7 (2026-12-09)

- The launcher, the overlay and ReSettlered II's pages in the game speak
  Italian (#20).
- All three follow one language: the one you choose in the language
  window, else the first of your system's preferred languages they speak.
- A GitHub button on the launcher's main page opens the project's page.
- Releases show their version before the revision, in the launcher and on
  the game's main menu: `v1.2.7 (c1188f8)`.
- `LEGAL.md` says what must never be shared and whom rights holders write
  to. It covers the main repository; forks are their owners' matter.

## v1.2.6 (2026-12-09)

- Press X to toggle building status. S still scrolls the map when keyboard
  scrolling is enabled (#19).
- The German game now always calls the geologist "Geologe" in job labels
  and on buttons.
- The docs record tests on Apple Silicon Macs, the Galaxy S26 Ultra and
  the Galaxy Tab S11.

## v1.2.5 (2026-12-08)

- New comfort patch "Activity window: pointer stays put", on by default:
  the pointer no longer jumps onto the window's first button and back
  (#18).

## v1.2.4 (2026-12-08)

- An update is installed only when its sha256 matches the one GitHub lists
  for the file (#4).
- After a silent update on Windows the program starts with the rights of
  the user who ran it, not as administrator (#6).
- A game that cannot be started says so, instead of "stopped with code -1"
  (#9).
- Release APKs are no longer debuggable, and only debug builds take a
  command line from other apps (#2, #3).
- The Discord status can no longer hang on a peer that stops halfway (#8).
- Fixes in DOS and DPMI memory handling and in the flags of chained
  services (#7), and a cleanup of the code (#10).

## v1.2.3 (2026-12-08)

- GOG copies installed with Heroic start: their missing `MISSION.DAT` is
  written as a new game has it.

## v1.2.2 (2026-12-08)

- Pressing "Open saved games" before the first start no longer leaves the
  game without its campaign progress.

## v1.2.1 (2026-12-08)

- Android builds the game with clang and lld at `-O2` on the phone;
  TinyCC stays as the fallback.
- Separate APKs for phones (arm64) and the emulator (x86_64).
- Dynamic resolution and UI scale on Android; percentages instead of the
  4:3 sizes.

## v1.2.0 (2026-12-08)

- Dynamic resolution: the game fills the window at any size and aspect,
  also when you resize it in a running game; UI and map scale apart (#12).
- The ReSettlered II overlay in a game, with Alt+O or a button in the game
  menu (#13).
- On Windows and Linux the bundled gcc builds the game, which then runs as
  fast as a build with make (#14).
- Grabbing the map with the right button keeps the pointer where it is,
  also at the screen's edge.

## v1.1.7 (2026-12-08)

- Fixed the GOG version's crash in the productivity window of the Roman
  campaign, and the crash after a geologist's report in the English and
  GOG versions.
- Paths with umlauts and spaces work on Windows (#11).

## v1.1.6 (2026-12-07)

- The launcher links to the other ReSettlered projects, for now
  ReSettlered IV.

## v1.1.5 (2026-12-07)

- The launcher downloads a SoundFont for General MIDI (GeneralUser GS,
  with its license) or takes a file of your own.

## v1.1.4 (2026-12-07)

- The language window in the launcher no longer closes as it opens.

## v1.1.3 (2026-12-07)

- Android: settings changed after the first game start take effect again.

## v1.1.2 (2026-12-07)

- New comfort patch "German texts: Geologe for Gelehrter".
- Android looks for updates too.

## v1.1.1 (2026-12-06)

- Android can keep its data when the app is removed, and says once when an
  older build starts.

## v1.1.0 (2026-12-06)

- The ReSettlered II page became a list of patches with groups and
  sub-patches, shared with the launcher.
- A smoother picture: drawing at the display's refresh rate, scrolling by
  fractions of a pixel, and figures that walk smoothly (off by default).
- Fixes for three faults of the ship transport, off by default.
- Cheats: every chapter of the Roman campaign and every land of the world
  campaign open.
- "Show frame rate" in the game's and the launcher's settings.
- A Linux tar.gz next to the AppImage, and the launcher on phones.
- Fixed a crash when ending a game.

## v1.0.0 (2026-12-05)

The first release: the launcher for Windows, macOS, Linux and Android
(early test) translates your own copy of the German, English or GOG 1.51.
It brings modern resolutions, wheel zoom, borderless fullscreen, game
speed up to 4x, keyboard scrolling, seafaring in free games, the maps and
music of Die Siedler DS, Korobo, the Discord status, saved games in a
data folder of their own, and updates from GitHub.
