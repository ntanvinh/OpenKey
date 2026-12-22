---
title: AI settings list only installed agent CLIs
author: Vinhnt
date: 2026-12-21
branch: master
cost: { minutes: 11, tokens: 110761 }
touches:
  - CHANGELOG.md
  - Sources/OpenKey/macOS/ModernKey/AIAssistant.m
  - Sources/OpenKey/macOS/ModernKey/AppDelegate.m
  - Sources/OpenKey/macOS/ModernKey/Base.lproj/Main.storyboard
  - Sources/OpenKey/macOS/ModernKey/ConvertToolViewController.mm
  - Sources/OpenKey/macOS/ModernKey/DictionaryPalette.m
  - Sources/OpenKey/macOS/ModernKey/MacroViewController.h
  - Sources/OpenKey/macOS/ModernKey/MacroViewController.mm
  - Sources/OpenKey/macOS/ModernKey/SettingsWindowController.m
  - Sources/OpenKey/macOS/ModernKey/StatusMenuController.m
---

## Decided
- 2026-12-21 owner: Settings > AI lists Codex/Claude Code/Antigravity only when the program is found on the computer; none found = no programs group at all (services + local AI only). macOS `SettingsWindowController aiFillProviderMenu:` (rebuilt in reloadAI, so on every windowDidBecomeKey); Windows `AISettingsDialog.cpp fillProviders()` + `g_providerRows` (row -> index of vai::providers(), refilled on WM_ACTIVATE).
- The provider in use stays listed even when its program is missing, so the "Chưa tìm thấy… / Chọn…" row still explains it; the saved choice is never changed silently. The AI window already lists only ready providers (AISettings isProviderReady).
## Watch out
- Windows chosenProvider() must go through g_providerRows; indexing vai::providers() by combo row is wrong now.
- Checked by a harness linking the Debug .o files with AIAgentCLI setSearchDirectoriesForTesting: (empty folder / fake `claude`); the popup itself was not seen on screen, Windows never run (check-windows.sh compiles only).
