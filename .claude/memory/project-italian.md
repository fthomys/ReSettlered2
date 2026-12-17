---
name: project-italian
description: Italian translation of the game's own texts served by the runtime DOS layer
metadata:
  type: project
---

The launcher's language window writes `ui_language` in `settings.ini`
(0 English, 1 German, 2 Italian). When it is Italian, `runtime/dos.c`
serves the files in `runtime/game_it.c` in place of the copy's
`DATA\TXT`, `DATA\TXT2` and `DATA\ONLINE` text files. That keeps the
game's own menus, messages, campaign letters, help, keyboard layout and
credits translated for every game version and text ID in one place.

**Why:** game text IDs and file formats differ per copy, while the DOS
layer sees the requested paths. The translation tables stay UTF-8 in
the source and are encoded to the game fonts' code page 437 when a file
is opened; the raw help, keys and credits keep the copy's line endings
and 1A markers.
