---
name: feedback-commits
description: Commit messages are a single line, no body and no trailers
metadata:
  type: feedback
---

Write commit messages as one line, without a body or trailers (no
`Co-Authored-By`, no "Generated with").

**Why:** the owner said "avoid multiline commits" (2026-12-05).

**How to apply:** `git commit -m "<one line>"`, nothing more.
