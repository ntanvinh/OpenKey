---
title: "AI window: pinned (Yêu thích) and user-written conversions, macOS and Windows (2026-12-25)"
author: Vinhnt
date: 2026-12-25
branch: master
cost: { minutes: 22, tokens: 423909 }
touches:
  - ".github/workflows/product-docs.yml"
  - ".github/workflows/windows-build.yml"
  - CHANGELOG.md
  - README.md
  - RELEASING.md
  - Sources/OpenKey/engine/DictStore.cpp
  - Sources/OpenKey/engine/DictStore.h
  - Sources/OpenKey/macOS/ModernKey/AIAssistant.h
  - Sources/OpenKey/macOS/ModernKey/AIAssistant.m
  - Sources/OpenKey/macOS/ModernKey/AILocalSetupController.m
---

## Decided
- Rules live once in engine/AIUserPresets.{h,cpp} (portable, ai_user_presets_test): max 10 pinned, max 50 own, a deleted one is unpinned, unknown/duplicate ids in the file are dropped, a title is one line. File ai-presets-user.json in the data folder; a file that is not JSON is kept as ai-presets-user-unreadable-*.json (same idea as snippets).
- A separate engine file, not AIPresets.cpp: the Mac has its own AIPresets.{h,m}, and a second AIPresets.h in the Xcode project would be ambiguous. Mac glue = AIPresetStore.mm, sheet = AIPresetManager.m; Windows = AIPresetManager.cpp.
- Tab "Yêu thích" = pinned in order, then own ones that are not pinned; it exists only when it has something. A pinned ready-made one has a second button there, so presetButtons (Mac) stays "the 25 in order" and favoriteButtons is separate. Own ones without a title or an instruction are only listed in the manager.
- The strip is rebuilt whole after a change. "Chuyển đổi nhanh:" is hidden when the tabs do not fit in one row.
## Tried and ruled out
- A tab row with caption + 5 tabs + "Tuỳ chỉnh…": wider than the 588 pt strip.
## Watch out
- The buttons are off while the box is empty. On the Mac the right-click menu still opens on them (tested); on Windows a disabled child gets no mouse message, so the parent finds the button with ChildWindowFromPointEx.
- Windows: the toggle is posted (kMessageTogglePin), because the button that sent WM_CONTEXTMENU is destroyed by the rebuild; new children go to the end of the Tab order, so buildPresets orders them after the input box.
- Tests must give the assistant a presetStore of their own (MakeAssistant does), or they read the owner's real file.
- NOT verified: anything run on Windows; the Mac sheet with a real keyboard on screen (tests open it transparent).
