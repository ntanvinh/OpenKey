---
title: "VOpenKey: English while VAir Browser's address field has the keyboard (EnglishField)"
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
  - scripts/dev.sh
---

## Decided
- `EnglishField` (ModernKey/EnglishField.{h,m}) watches the front app's focused field with an AXObserver (`kAXFocusedUIElementChangedNotification`), but only for VAir Browser: `vn.io.lssoft.vairbrowser`, plus `com.github.Electron` for its dev build. It sets `AXManualAccessibility` (as CaretLocator already does), reads `AXDOMIdentifier` off the main thread, and acts on the main thread.
- Rule: `AXDOMIdentifier == "vair-address"` (VAir's `ADDRESS_FIELD_ID` in AddressBar.tsx). Entering the field with Vietnamese on calls `SetLanguageQuietly(0)` (OpenKey.mm: the same switch as Smart Switch's `onImputMethodChanged:NO`, not remembered for the app). Leaving it gives Vietnamese back, unless the person switched it back themselves inside the field.
- `activeAppChanged` calls `frontApplicationWillChange` (gives Vietnamese back) before `OnActiveAppChanged`, so Smart Switch never learns the next app as English, then `frontApplicationDidChange` (watch the new app and check its focused field). `applicationWillTerminate` calls `stop`, so the saved InputMethod stays the person's.
- The scope is VAir only (owner's choice, 2026-11-29). Safari and Chrome address bars would need their own AX identities checked first.

## Tried and ruled out
- Matching subrole AXSearchField: every web search box has it.

## Watch out
- Measured with a Swift AXObserver on a real VAir, using real input. A click on the field gives AXWebArea, then `vair-address` (order kept by the serial queue). A click on the page or Enter gives AXWebArea. ⌘L gives `vair-address`. Playwright clicks do NOT move native focus between web views, so they miss the second focus into the field: test with real CGEvent clicks.
- Test: `Sources/OpenKey/macOS/tests/run-english-field-test.sh` (standalone clang, stubs `vLanguage` and `SetLanguageQuietly`); `VOK_PROBE_PID=<VAir pid>` probes a running VAir.
- Don't run scripts/dev.sh to check a build while the person's VOpenKey runs: it installs over it. Build with xcodebuild into a temp derivedData and CODE_SIGNING_ALLOWED=NO.
