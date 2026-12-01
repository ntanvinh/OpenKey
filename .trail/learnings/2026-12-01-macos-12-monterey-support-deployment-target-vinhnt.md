---
title: macOS 12 Monterey support (deployment target 12.0)
author: Vinhnt
date: 2026-12-01
branch: master
cost: { minutes: 17, tokens: 138302 }
touches:
  - CHANGELOG.md
  - Sources/OpenKey/macOS/OpenKey.xcodeproj/project.pbxproj
  - Sources/OpenKey/win32/OpenKey/OpenKey/OpenKey.rc
  - marketing/releases/notes/3.7.35.md
  - README.md
  - Sources/OpenKey/macOS/ModernKey/AppDelegate.m
  - Sources/OpenKey/macOS/ModernKey/LoginItem.h
  - Sources/OpenKey/macOS/ModernKey/LoginItem.m
  - Sources/OpenKey/macOS/ModernKey/ShortcutRecorder.m
  - Sources/OpenKey/macOS/ModernKey/VOKUI.m
---

## Decided
- 2026-12-01: minimum macOS lowered 13.0 -> 12.0 so 2015 MacBook Pros (max macOS 12.7.6) can run the app. Build settings make unguarded newer APIs a build error (-Werror=unguarded-availability[-new]).
- Open at login on macOS 12: LaunchAgent ~/Library/LaunchAgents/<bundle id>.login.plist running `/usr/bin/open <app>` (LoginItem.m); on 13+ SMAppService, and the leftover plist is removed.
- SF Symbols newer than the target get a stand-in in OlderSymbol() (VOKUI.m); scripts/check-sf-symbols.py (run by release.sh) checks every name against CoreGlyphs name_availability.plist.
## Tried and ruled out
- LSSharedFileList login items: header no longer in the macOS 27 SDK. SMLoginItemSetEnabled: needs a helper app in Contents/Library/LoginItems, which the project no longer builds.
## Watch out
- The compiler never sees SF Symbol names: a too-new name just shows nothing. quaternarySystemFillColor is macOS 14 only.
- Nothing was run on a real macOS 12 machine (only built with minos 12.0 + unit tests here).
