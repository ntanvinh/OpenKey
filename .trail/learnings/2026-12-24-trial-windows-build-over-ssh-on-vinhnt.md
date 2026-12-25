---
title: Trial Windows build over SSH on pc-mint with llvm-mingw
author: Vinhnt
date: 2026-12-24
branch: master
touches:
  - ".github/workflows/product-docs.yml"
  - ".github/workflows/windows-build.yml"
  - RELEASING.md
  - scripts/build-windows-container.sh
  - scripts/build-windows-remote.sh
---

## Decided
- scripts/build-windows-remote.sh builds OpenKey64/32.exe and OpenKeyUpdate.exe on pc-mint (docker, llvm-mingw) without GitHub or Visual Studio, about a minute. It is a trial: release.sh still uses release-windows.yml until the owner has typed with the zip on a real Windows machine.
- No self-hosted runner for this repository: it is public. GitHub's standard runners cost no minutes for a public repository, and Actions work again (3.7.36 got its Windows zip on 2026-12-10), so the block of 3.7.35 is over.
## Tried and ruled out
- Compiling OpenKey.rc alone: the program starts but has no dictionaries, they are in Features.rc. The script takes every ResourceCompile of the vcxproj and checks the bytes are inside the program.
- Wine without a HOME of its own exits 1 for every program, also Microsoft's build: that is the test's fault, not the program's.
## Watch out
- Resources have the same count, types and names as the released 3.7.36; the trial needs the UCRT (Windows 10+), Visual Studio's build links it in.
- In Wine without a display it only shows that the programs start and stay up. Typing, the hook and the windows are untested.
