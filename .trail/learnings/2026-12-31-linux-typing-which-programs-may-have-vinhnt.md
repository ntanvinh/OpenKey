---
title: "Linux typing: which programs may have their text changed, and which must show the word underlined"
author: Vinhnt
date: 2026-12-31
branch: master
cost: { minutes: 94, tokens: 1070524 }
id: l-a1f09844
scope: repo
status: active
replaces: l-fb03f1dc
src: agent
touches:
  - scripts/release.sh
---

## Decided
The Linux app is one process that is both an IBus engine and a GTK 3 program, sharing the portable engine with macOS and Windows. Every printable character is committed by us, also plain ones.
A word is changed in place only in programs that really do it right. It is shown underlined until the word ends in terminals, in Firefox and its relatives (they work out where to delete from an old copy of the page: about 2 of 9 lines wrong at 30 ms per key), and in everything IBus reaches through the desktop under Wayland (Chrome says its text can be changed and then ignores the deletion: "Tieêngiếng").
Old X11 programs get one committed text at a time, because Xlib hands waiting texts back in reverse order; that was the misplaced space in xterm.
Under Wayland a background program cannot place a window or read the clipboard: suggestions and the letter case list go to the panel of IBus, messages to the notifications of the desktop.
The release attaches the .deb, and a Linux build that fails never stops the release of the others.
In the code: `usesPreedit`, `isGecko`, `g_viaDesktop`, `writeLate`, `showListInPanel` in `Sources/OpenKey/linux/src/Typing.cpp`; `Sources/OpenKey/linux/src/CaseBar.cpp`; `.github/workflows/release-linux.yml`; `wait_for_linux` in `scripts/release.sh`.

## Tried and ruled out
Returning unhandled letters to the program: letters change places under load.
The synchronous call that sets the global IBus engine: deadlock, IBus asks this same process while it waits.
Treating key value 0 as a key: libX11 makes such events to deliver text to xterm.
Reading JSON numbers under the Vietnamese locale: 0.5 becomes 0, so the number format stays "C" and commas are put in for display.

## Watch out
A real desktop can be tried without touching the owner's screen: Cinnamon in Xvfb inside bwrap with its own home, GNOME Shell nested in Xvfb in a container (it needs a system bus and something that owns the login1 name).
GTK 4 programs under Wayland do not tell the selected text, so the letter case list cannot open there. Shortcuts under Wayland work only with a text field in front.
Not tried: KDE Plasma, online AI services with an API key, arm64. The GitHub workflows have never run.
