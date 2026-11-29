---
title: "Check releases on GitHub, not local tags, before adding to a version's notes"
author: Vinhnt
date: 2026-11-29
branch: master
cost: { minutes: 2, tokens: 39575 }
touches:
  - CHANGELOG.md
  - Sources/OpenKey/macOS/OpenKey.xcodeproj/project.pbxproj
  - Sources/OpenKey/win32/OpenKey/OpenKey/OpenKey.rc
  - marketing/releases/notes/3.7.33.md
  - marketing/releases/notes/3.7.34.md
  - scripts/version.sh
---

## Decided
- 3.7.33 WAS released (GitHub release v3.7.33, published 2026-11-22, tag at acc4f2e, assets dmg only, no Windows zip). The Nov 25 learning saying it had no tag/release was wrong: the local clone simply lacked the tag.
- The AI login-status, Secure Input holder and VAir Browser English-field changes moved to 3.7.34 (build 112): CHANGELOG entry + marketing/releases/notes/3.7.34.md. 3.7.33 notes/CHANGELOG restored to what shipped (date 22/11/2026).

## Watch out
- `git tag` / `git describe` locally can miss release tags. Before deciding "not released yet", run `git fetch --tags origin` and `gh release list -R ntanvinh/OpenKey` (plain `gh release list` points at upstream tuyenvm/OpenKey and shows 2.0.5).
- Never add bullets to the notes or CHANGELOG of a version that is already on GitHub; bump with `scripts/version.sh bump patch` instead.
