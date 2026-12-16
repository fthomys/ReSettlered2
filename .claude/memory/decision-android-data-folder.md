---
name: decision-android-data-folder
description: Android keeps saves, settings and the log in a shared folder the player chooses, written directly with all files access; game/ and gen/ stay in the app's storage
metadata:
  type: project
---

The owner chose (2026-12-16) to do what ReSettlered IV does: on Android
the player picks a data folder before the first start's welcome
(`Documents/ReSettlered2` suggested), what the app kept so far moves there
once, and the runtime then writes there with plain paths under All files
access (`MANAGE_EXTERNAL_STORAGE`). Players without root must reach their
saves and the log. "Keep in the app" with a warning is the fallback for
players who refuse the access, and for the day Android drops it.

**Why:** ReSettlered IV tried a document tree with a mirrored private copy
first and dropped it as needless complexity; copies of `game/` and `gen/`
in shared storage were declined there, since shared storage cannot run
code and other apps could change it.

**How to apply:** do not bring back mirroring or copies of `game/` and
`gen/` in the shared folder without asking. Details in docs/android.md,
Data folder; ReSettlered IV is `../Resettlered4`.
