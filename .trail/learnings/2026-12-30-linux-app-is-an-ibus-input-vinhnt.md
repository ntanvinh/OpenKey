---
title: "Linux app is an IBus input method that commits every letter itself, tested in containers"
author: Vinhnt
date: 2026-12-30
branch: master
cost: { minutes: 1, tokens: 10217 }
id: l-fb03f1dc
scope: repo
status: active
src: agent
---

## Decided
The Linux app is one process that is both an IBus engine and a GTK 3 program, sharing the portable engine with macOS and Windows, because an input method is the only way to change text in every program without reading the whole keyboard, and one process keeps settings, windows and typing in step.
Every printable character is committed by us, also plain ones: when plain letters were handed back to the program and corrected ones committed, the two routes overtook each other at speed and "việt" became "tiệt".
End-to-end tests run in containers with their own virtual screen, D-Bus and IBus, so the desktop in use on the test computer is never touched.
In the code: `Sources/OpenKey/linux/src/Typing.cpp`, `Sources/OpenKey/linux/src/Ui.cpp`, `Sources/OpenKey/linux/tests/run-e2e.sh`, `scripts/build-linux.sh`.

## Tried and ruled out
Returning unhandled letters to the program: letters change places under load.
The synchronous `ibus_bus_set_global_engine`: deadlock, because IBus asks this same process for the engine while it waits. Use the async call.
Treating key value 0 as a key: libX11 makes such false key events to deliver committed text to xterm, so they must be ignored.
Letting GTK choose the height of a scrolled page: it measures at the smallest width, so windows were as high as the screen and half empty. `Ui::fill` measures at the real width.

## Watch out
Not tried: Wayland, a real Cinnamon or GNOME login, real AI services and CLIs. xterm can still misplace a space at about 8 ms per key under load.
The package needs Ubuntu 24.04 libraries. The release script does not build or attach it yet; the update check looks for the exact amd64 file name.
The shared converter turns accented capitals into small letters on every platform (found here, not changed).
