---
title: "macOS permissions: Accessibility only, no Input Monitoring"
author: Vinhnt
date: 2026-12-03
branch: master
cost: { minutes: 29, tokens: 264988 }
touches:
  - README.md
  - Sources/OpenKey/macOS/ModernKey/AppPermissions.h
  - Sources/OpenKey/macOS/ModernKey/AppPermissions.m
  - Sources/OpenKey/macOS/ModernKey/PermissionWindowController.m
  - Sources/OpenKey/macOS/ModernKey/SettingsWindowController.m
  - Sources/OpenKey/macOS/tests/run-suggestion-apps-test.sh
  - Sources/OpenKey/macOS/tests/permission_window_test.m
  - Sources/OpenKey/macOS/tests/run-permission-window-test.sh
  - marketing/releases/notes/3.7.36.md
  - version.json
---

## Decided
- 2026-12-03: the macOS app requires only Accessibility. AppPermissions.allGranted = AXIsProcessTrusted(); the Input Monitoring row is gone from the first window and from Settings > Hệ thống > Quyền. Reason: on macOS 12 (2015 MacBook Pro) the Input Monitoring switch never turned on in the running app, so the keyboard hook never started.
- Basis: the keyboard hook is an active (filtering) CGEventTap at kCGSessionEventTap, which macOS gates on Accessibility; Input Monitoring is for listen-only taps. Upstream OpenKey (before f96af55) asked for Accessibility only on every macOS since 10.10.
## Tried and ruled out
- Verifying on this Mac: the shell's responsible app has both permissions, so "Accessibility without Input Monitoring" cannot be reproduced here without changing TCC.
## Watch out
- Only Diagnostics' listen-only DELIVERY tap (Debug) needs Input Monitoring; it already logs when it cannot be made.
- tests/run-permission-window-test.sh fakes AXIsProcessTrusted / CGPreflightListenEventAccess with -D and fails if anything asks for Input Monitoring again.
- Not run on a real macOS 12 machine.
