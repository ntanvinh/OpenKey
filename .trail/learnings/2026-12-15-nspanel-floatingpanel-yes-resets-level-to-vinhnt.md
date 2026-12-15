---
title: "NSPanel floatingPanel=YES resets level to 3: suggestion bar was under VAssistant's chat (2026-12-15)"
author: Vinhnt
date: 2026-12-15
branch: master
cost: { minutes: 6, tokens: 91158 }
touches:
  - Sources/OpenKey/macOS/ModernKey/AIAssistant.m
  - Sources/OpenKey/macOS/ModernKey/CapsLockToast.m
  - Sources/OpenKey/macOS/ModernKey/CaseBarPanel.m
  - Sources/OpenKey/macOS/ModernKey/Info.plist
  - Sources/OpenKey/macOS/ModernKey/SnippetPalette.m
  - Sources/OpenKey/macOS/ModernKey/SuggestionPanel.m
  - Sources/OpenKey/macOS/OpenKey.xcodeproj/project.pbxproj
  - Sources/OpenKey/macOS/tests/capslock_test.m
  - Sources/OpenKey/macOS/tests/case_bar_test.m
  - Sources/OpenKey/macOS/tests/suggestion_panel_test.m
---

## Decided
- Root cause, measured with CGWindowListCopyWindowInfo: the suggestion bar (608x34) ran at layer 3, not 101. `floatingPanel = YES` sets the panel level to NSFloatingWindowLevel, and it came AFTER `level = NSPopUpMenuWindowLevel`. VAssistant's Electron chat overlay is `setAlwaysOnTop(true, 'floating', 1)` = layer 4, so it covered the bar.
- Fixed by setting `floatingPanel` first, then `level`, in SuggestionPanel.m, CaseBarPanel.m, CapsLockToast.m, AIAssistant.m (now really NSStatusWindowLevel 25) and SnippetPalette.m. AILightbox.m already had the right order.
- Regression checks: panel.level == NSPopUpMenuWindowLevel in suggestion_panel_test.m, capslock_test.m, case_bar_test.m (the suggestion check fails against the old code).
## Tried and ruled out
- Windows is not affected: SuggestionBar::showBelow calls SetWindowPos(HWND_TOPMOST) on every show, which puts it on top of other topmost windows.
## Watch out
- Any new NSPanel: set floatingPanel BEFORE level, or the level silently becomes 3. Check real layers with a CGWindowList swift script (kCGWindowLayer), not the source.
