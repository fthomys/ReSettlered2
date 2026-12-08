---
name: ts2ge-architecture
description: "Where ReSettlered II's state lives, and the owner's standing preferences that the docs do not record"
metadata:
  type: project
---

The state of the project is in the repo, not here: what works in
`README.md`, what is open in `docs/roadmap.md`, how it works in
`docs/architecture.md` and `docs/launcher.md`, what the game does in
`docs/game-notes.md`. Read them before changing a part.

Owner's standing preferences, with their reasons:

- Players never need a command line; everything goes through the launcher
  window.
- A smooth picture is the first priority (the game felt jerky next to
  Return to the Roots, on the phone too). Return to the Roots is GPL:
  ideas only, no code.
- Every gameplay change is a switchable patch; see [[project-patches-screen]].
- The Discord status talks to the client's socket, no SDK (closed source,
  adds nothing for a status line). The name above the status comes from
  the application in Discord's developer portal (ID 1578418827870347360)
  and is renamed there by hand.
- The launcher's line on ReSettlered IV stays free of state claims that go
  stale (the owner calls IV playable).
- Touch on Android must be thorough and not look cheap. The owner dropped
  the side bar for full width, finds the game's windows too small on a
  phone, and wants roads by finger drag, then a magnifier and a ring menu.
  Menus stay 4:3 with blurred sides.
- The language in the launcher is a chooser window, not a button naming the
  other language.
- Player-visible texts get a copywriting pass; no AI phrasing.
- TinyCC may go entirely on Windows and Linux later; Zig is the option for
  when macOS should be fast.
- The owner keeps the Android release keystore (alias `resettlered`); debug
  APKs are signed with it too.
- GitHub issues: a commit names its issue (`#N`), and the issue is closed
  without a comment once the commit is pushed.

Known flaky: `tests/scripts/launcher.txt` with the offscreen driver on
Windows is timing-sensitive.
