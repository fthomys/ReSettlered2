---
name: project-supported-versions
description: "Outwardly only GOG's German, French, Polish and English (US) editions are supported; two extra hashes are accepted quietly; no unknown-EXE report"
metadata:
  type: project
---

Supported and tested, and the only thing the README, the launcher's texts
and the changelog name: GOG's German, French, Polish and English (US)
editions. Their `S2.EXE` is the German 1.51, the English (UK) 1.51 (French
and Polish, the Polish with two bytes changed) and the GOG English (US) one.

The Polish file and a second German file (from a player's report) are
accepted through `sha256_variants` in the configs. They are not named
outside the configs, `docs/game-notes.md` and the dev docs: no hashes and
no issue numbers in the README, the changelog or the launcher. Any other
`S2.EXE` is refused with a plain message that names the GOG editions.

The report on an unknown `S2.EXE` (the "Copy the report" button,
`unknown-exe.txt`, `tools/exediff.py`) was removed in v1.3.0.

**Why:** the owner decided on 2026-12-11: outwardly only the GOG editions
work, that is enough. The extra files may keep working, but quietly.

**How to apply:** answer a report on another `S2.EXE` with "not supported",
and add no further hashes. A new version needs the owner's go and the file
at hand ([[project-ts2ge-recomp]]); `docs/development.md` has the steps.
