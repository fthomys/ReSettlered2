---
name: project-patches-screen
description: Owner's decisions (2026-12-06) for turning the ReSettlered II settings page into a Patches page with checkboxes and sub-patches
metadata:
  type: project
---

Owner decided on 2026-12-06: the game's ReSettlered II page becomes a
Patches page. Unchecked means unpatched (the game as in 1996).

- Only patches that change the game are on it (keyboard camera, middle
  drag, grabbing the map, wheel zoom, speed, seafaring, later bug fixes).
  Fullscreen, scaling, music and Discord stay settings on a page of their
  own.
- Base patches the game needs or that are the project's frame (map frame
  for any resolution, big resolutions, name in the main menu, the map
  buttons ReSettlered II and Siedler DS) are always on and not listed.
- Sub-patches stand indented under their patch and are grey while it is
  off. Patches with a value (camera speed, starting speed) get a
  sub-entry that steps through the values.
- One page with group headings (Komfort, Spiel, later Fehlerbehebungen).
- Defaults: comfort patches on, game-changing ones (seafaring, fixes) off.
- All patches take effect at once, in the running game too (owner changed
  this the same day: first it was "from the next game"). Ticking a game
  patch asks first (game: a page, launcher: a modal) because saved games
  started without it may break.
- First start of the launcher: two ticks, "Komfort-Patches" (on) and
  "Spiel-Patches" (off); the launcher's main page has a Patches button
  below Tools (owner, later the same day: not inside Settings) with the same
  patch list as the game.
- Android: everything that makes no sense on a phone is left out
  (Discord, keyboard camera, middle mouse button).

**Why:** the owner wants players to see exactly what differs from the
original and switch each piece.

- Since 2026-12-06 a third group "Fehlerbehebungen" (PATCH_FIX, asks
  first like game patches); its first patch "Seefahrt-Fehler beheben" has
  the ship fixes as sub-patches. The game's patch page scrolls with
  Hoch/Runter buttons once it has more than 14 rows.

- A fourth group "Cheats" (PATCH_CHEAT, asks nothing, off at the first
  start): "Römische Kampagne: alle Kapitel frei" (unlock.c). patch_asks()
  says which groups ask (game and fixes).

**How to apply:** new gameplay changes (like the seafaring fixes the owner
asked for after a Reddit thread) are added as patches in this list, off by
default. See [[ts2ge-architecture]].

- 2026-12-07 (1.1.2): comfort patch "Geologe statt Gelehrter" (geologist.c, on by default, offered on phones): ONGAME and NAMES texts only, not the campaign letters. Owner put the rest of the 1.1.2 ideas on the roadmap: crash fix for EN/GOG configs, launcher first-start overlap, seafaring route leaks.

- 2026-12-08 (issue #18): comfort patch "Aktionsfenster: Zeiger bleibt stehen" / "Activity window: pointer stays put" (pointer.c, key pointer_stays, on by default, not on phones). FN_POINTER_TO (DE/EN 0x4454e4, GOG 0x445230) is called only by the activity window: onto its first button when it opens or refreshes, back to the clicked spot when it closes; the patch skips all three. It sits after wheel zoom, so the Patches page has one row more (patches-page.txt clicks moved down 25 px). Owner tested it in the German game; EN/GOG built but not played.
