---
title: "Release failed at dmg notarization: keychain profile vanished mid-run"
author: Vinhnt
date: 2026-12-01
branch: master
cost: { minutes: 1, tokens: 43665 }
touches:
  - CLAUDE.md
  - scripts/release.sh
---

## Decided
- "No Keychain password item found for profile" at the dmg notarize step (after the app zip was Accepted with the same profile) means the notarytool profile was deleted from the keychain while the release ran. Not a project bug.
- release.sh notarize() now detects that message and says the profile vanished, with the store-credentials command. CLAUDE.md has a rule under "Release workflow resilience".

## Tried and ruled out
- Stale build/dmg staging: release.sh deletes build/dmg and the build dir at the start of each run, nothing to clean.
- Keychain lock: login keychain is no-timeout; the item itself was gone (security find-generic-password finds nothing).

## Watch out
- Check with `xcrun notarytool history --keychain-profile <name>`; if it fails, the person must re-run `xcrun notarytool store-credentials <name> ...` (needs Apple ID + app-specific password). Do not change scripts to work around it.
