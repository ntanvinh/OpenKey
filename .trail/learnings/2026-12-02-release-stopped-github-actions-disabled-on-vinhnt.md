---
title: "Release stopped: GitHub Actions disabled on the fork (3.7.35)"
author: Vinhnt
date: 2026-12-02
branch: master
cost: { minutes: 1, tokens: 46403 }
touches:
  - CLAUDE.md
  - scripts/release.sh
---

## Decided
- "HTTP 422: Actions has been disabled for this repository" from `gh workflow run release-windows.yml` is a repo setting on ntanvinh/OpenKey (a fork of tuyenvm/OpenKey), not a script bug. Fix: Settings > Actions > Allow all actions, then `scripts/release.sh current --yes` resumes (dispatches the Windows build).
- Added `need_actions` in scripts/release.sh: checks `gh api repos/$REPO/actions/permissions` .enabled and the workflow state before building/notarizing, and again when dispatch fails. Unreadable setting = warn and go on.
- No version bump for this: a bump would break resuming the already published release.

## Tried and ruled out
- Toggling Actions via `gh api -X PUT .../actions/permissions` from an agent: outward-facing setting change, leave to the owner. By the time it was checked (2026-12-02) Actions were already enabled again.

## Watch out
- Without Actions the release:published event is lost; the release has dmg but no Windows zip until the resume dispatches it.
