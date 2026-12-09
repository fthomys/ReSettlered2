---
name: project-ts2ge-recomp
description: "ReSettlered II: static recompiler for Settlers II Gold (S2.EXE, DOS/4GW LE) to native code; hard constraints"
metadata:
  type: project
---

Goal: "Die Siedler II Gold Edition" 1.51 played natively on Windows, Linux,
macOS and Android. `S2.EXE` is a Watcom C++ DOS/4GW LE binary; the German,
English (UK) and GOG English (US) builds are supported, each with its
config picked by sha256 (`docs/development.md`).

**Hard requirement:** no DOSBox and no DOS emulation of any kind. Game code
is recompiled to C; DOS, DOS/4GW, BIOS and hardware services are answered
by a native runtime on SDL3.

**Distribution:** the public repo `fthomys/ReSettlered2` ships only the
recompiler, the runtime and the launcher. Game files and everything made
from them (`orig*/`, `gen/`, `build/`) are ignored by git; every player
brings their own copy.

**License:** GPL-3.0-or-later; third-party code keeps its own
(`CREDITS.md`).

**How to apply:** never commit game-derived data. The owner writes German
or English; answer in the same language. See [[ts2ge-architecture]].
