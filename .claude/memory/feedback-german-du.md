---
name: feedback-german-du
description: German texts for players say du, never Sie; Italian stays with Lei
metadata:
  type: feedback
---

Every German text a player reads addresses them with "du": the launcher
(`runtime/launcher_de.c`), the game's ReSettlered II pages
(`patches/s2/lang_de.c`), the overlay (`runtime/overlay.c`) and the
packages (`packaging/README.txt`, `installer.iss`, the `.desktop` file).
Italian keeps "Lei".

**Why:** the owner switched from "Sie" on 2026-12-16, as in ReSettlered IV.

**How to apply:** write new German texts with du and look at the German
page in a screenshot, since German runs longer.
