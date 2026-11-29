---
title: "VOpenKey EnglishField: every Accessibility message off the main thread, checked end to end"
author: Vinhnt
date: 2026-11-29
branch: master
touches:
  - Sources/OpenKey/macOS/ModernKey/AppDelegate.m
  - Sources/OpenKey/macOS/ModernKey/OpenKey.mm
  - Sources/OpenKey/macOS/OpenKey.xcodeproj/project.pbxproj
  - Sources/OpenKey/macOS/ModernKey/EnglishField.h
  - Sources/OpenKey/macOS/ModernKey/EnglishField.m
  - Sources/OpenKey/macOS/tests/english_field_test.m
  - Sources/OpenKey/macOS/tests/run-english-field-test.sh
---

## Decided
- `EnglishField` sends no Accessibility message from the main thread. That includes setting `AXManualAccessibility`, `AXObserverAddNotification` / `RemoveNotification`, and reading the focused element. All of it goes through its serial queue. The main thread only adds and removes the observer's run-loop source and switches the language. Reason: the event tap runs on the main run loop (`OpenKeyManager initEventTap`, `CFRunLoopGetCurrent`), and a main thread stuck on a slow app has cost the tap before (learning of 2026-11-09).
- A generation counter (bumped on every front-app change and on stop) throws away answers and late observers about the previous app. Observer and element are always released on the queue, after anything still using them.

## Watch out
- End-to-end check that works: link `EnglishField.m` into a tiny harness with a stub `SetLanguageQuietly` that prints, start a throwaway VAir (Playwright `_electron`, VAIR_BACKGROUND=0, temp VAIR_DATA_DIR), and drive it with real CGEvent clicks and `osascript` ⌘L. Result on 2026-11-29: English, Vietnamese, English, Vietnamese, in that order. The window takes the foreground for about 15 s.
