---
title: "GitHub blocks Actions on the fork: release goes out macOS-only instead of stopping"
author: Vinhnt
date: 2026-12-02
branch: master
cost: { minutes: 1, tokens: 997 }
touches:
  - CLAUDE.md
  - scripts/release.sh
  - version.json
---

## Decided
- ntanvinh/OpenKey (fork of tuyenvm/OpenKey): `actions/permissions` says enabled=true, workflows "active", yet every dispatch gets HTTP 422 "Actions has been disabled for this repository" and pushes start no run (none since 2026-12-01 12:16). GitHub blocked Actions itself; re-saving the setting (PUT enabled=true) and `workflow enable` change nothing. Only the owner (Actions tab when signed in / GitHub Support) can lift it.
- Detection without side effects: POST `actions/workflows/release-windows.yml/dispatches` with a ref that does not exist. Blocked repo → "Actions has been disabled…"; working repo (checked on vandroid-mirroring) → "No ref found for: …". `actions_problem` in scripts/release.sh does this.
- When GitHub will not run Actions, the release is not stopped (`skip_windows`): macOS goes out, version.json announces macOS only, `current --yes` later adds Windows. A Windows build that runs and fails still stops (fixable in the project).
- VApp Manager now resumes a release whose tag is already on GitHub (choice `resumable`, request `resume: true`) for scripts that have RESUME_RELEASE; before, the retry after the AI fix stopped at "v3.7.35 is already released on GitHub".

## Tried and ruled out
- The earlier `need_actions` (setting + workflow state only): passes on this repo, so a release would still build/notarize for ~3 min and die at the dispatch.

## Watch out
- v_ice_bartender is also a fork with the same script shape; it has no Windows workflow problem today but the same block can happen there.
