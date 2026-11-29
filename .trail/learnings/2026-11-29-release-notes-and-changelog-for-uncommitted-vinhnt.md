---
title: "Release notes and CHANGELOG for uncommitted EnglishField change, dates to deploy day"
author: Vinhnt
date: 2026-11-29
branch: master
cost: { minutes: 1, tokens: 35405 }
touches:
  - CHANGELOG.md
  - CLAUDE.md
  - Sources/OpenKey/macOS/ModernKey/AppDelegate.m
  - Sources/OpenKey/macOS/ModernKey/OpenKey.mm
  - Sources/OpenKey/macOS/OpenKey.xcodeproj/project.pbxproj
  - marketing/releases/notes/3.7.33.md
  - Sources/OpenKey/macOS/ModernKey/EnglishField.h
  - Sources/OpenKey/macOS/ModernKey/EnglishField.m
  - Sources/OpenKey/macOS/tests/english_field_test.m
  - Sources/OpenKey/macOS/tests/run-english-field-test.sh
---

## Decided
- The 3.7.33 notes (en-US and vi) and the CHANGELOG got the VAir Browser address-field bullet. Both dates were set to the deploy day, 2026-11-29. A CLAUDE.md rule now says uncommitted user-visible code counts as landed.
## Tried and ruled out
- Nothing was ruled out. The check `ROOT=$PWD bash -c 'source scripts/release-notes.sh; notes_problem 3.7.33'` needs ROOT set before sourcing, otherwise it reports a missing file.
## Watch out
- The notes front matter date and the CHANGELOG heading date (dd/mm/yyyy) must be changed together.
