---
title: "Secure Input: macOS Vietnamese IM now types for VOpenKey whoever holds it (owner 2026-12-10)"
author: Vinhnt
date: 2026-12-10
branch: master
cost: { minutes: 27, tokens: 223223 }
touches:
  - README.md
  - Sources/OpenKey/macOS/ModernKey/InputSourceGuard.h
  - Sources/OpenKey/macOS/ModernKey/InputSourceGuard.m
  - Sources/OpenKey/macOS/ModernKey/SecureInputMonitor.h
  - Sources/OpenKey/macOS/ModernKey/SecureInputMonitor.m
  - Sources/OpenKey/macOS/tests/input_source_guard_test.m
  - Sources/OpenKey/macOS/tests/run-input-source-guard-test.sh
  - Sources/OpenKey/macOS/tests/secure_input_holder_test.m
  - marketing/releases/notes/3.7.36.md
---

## Decided
- Owner 2026-12-10: when secure input blinds VOpenKey AI (holder could not be found), Vietnamese must still be typed with macOS' own Vietnamese IM. Replaces the 2026-10-13/11-09 rule "only for an ordinary app in the BACKGROUND", which never fired (macOS names the front app).
- `SecureInputMonitor +fallbackDecisionFor:` returns Yes/No/Undecided for the app macOS names (= the front app). No: password-field verdict (SensitiveFieldSensitive), system program / lock screen / other session / helper or menu bar app / nobody named, Secure Keyboard Entry, own NSSecureTextField. Undecided (state kept): verdict not back yet, or a regular app that is not in front (name lag after a switch). Engages 1 s (`SecureInputFallbackDelay`) after the first Yes; a No gives the source back at once.
- Field verdict re-asked every `kFieldRecheckInterval` (1 s, counted from the ANSWER, not the question) only while VOpenKey is Vietnamese and the kill switch is on, off the main thread, skipped while one is in flight (`_fieldQueryInFlight`, `_fieldQueryCount`).
- `InputSourceGuard enforce` does nothing while `+[SecureInputMonitor isSecureInputOn]`, and re-enforces on `SecureInputMonitorDidChangeNotification` once released. Seen in the owner's log 2026-12-10 09:59:30: they picked Simple Telex by hand and the guard sent them back to ABC within 10 ms.

## Tried and ruled out
- Finding the real holder from the unified log at the onset second (09:57:30): nothing about secure input is logged. Live processes started near the onset: none. Holder still unknown; suspects in the diagnostics log were Playwright/headless Chrome runs (python3.13 -> node), Remote Desktop Manager, MacPass, an orphaned Playwright Electron of v_app_manager (ppid 1, since the day before).
- Testing with the real frontmost app: flaky while the owner switches apps; `+setFrontmostApplicationForTesting:` was added. Waiting for `askedCount` only (provider started) is not enough, the answer must reach the main thread: test probes the private `+fieldQueryInFlight`.

## Watch out
- NOT verified live: the real AX verdict in real password fields while the IM types, the real switch with a real background holder.
- `~/.local/bin/nas-v-automount.sh` (launchd) ran `mount volume smb://...nas-v.local/music` every 1-2 min, popping NetAuthAgent password dialogs that take focus and hold secure input themselves (role System -> no fallback there, correct).
- Mutation check: password field ignored, no recheck, engage before verdict, lag treated as No, no delay, recheck every poll: all caught by the holder test; guard: no secure check, no release observer: caught.
