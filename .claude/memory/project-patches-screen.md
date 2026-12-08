---
name: project-patches-screen
description: Owner's rules for the Patches page: what is a patch, groups, defaults, sub-patches, phones
metadata:
  type: project
---

The ReSettlered II page is a list of patches; unticked means the game as in
1996. The list is `runtime/patchlist.h`, shared by the game's page, the
overlay and the launcher; `docs/patches.md` describes it for players.

- Only changes to the game are patches. Fullscreen, scaling, music and
  Discord are settings on a page of their own.
- The base the project needs (map frame, large resolutions, the name on
  the main menu, the map chooser's buttons) is always on and not listed.
  So is "Geologe" for "Gelehrter" in the German texts: the owner made it a
  fixed text fix, not a patch (2026-12-08).
- Groups: Comfort (on by default, act at once), Game and Fixes (off by
  default, ask before switching on), Cheats (off, ask nothing).
- Sub-patches stand indented under their patch and are grey while it is
  off; a patch with values gets a sub-entry that steps through them.
- Every patch acts at once, in a running game too.
- The launcher's first start has two ticks, comfort (on) and game (off);
  its main page has a Patches button of its own, not inside Settings.
- On a phone, what needs a keyboard or a mouse is left out.

**Why:** the owner wants players to see exactly what differs from the
original and to switch each piece.

**How to apply:** a new gameplay change becomes a patch in this list, off
by default when it changes how the game plays. See [[ts2ge-architecture]].
