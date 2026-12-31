---
title: "A release check must read GitHub's answer whole before searching it, or it fails at random"
author: Vinhnt
date: 2026-12-31
branch: master
cost: { minutes: 4, tokens: 102512 }
id: l-c8a1f72e
scope: repo
status: active
src: agent
touches:
  - scripts/release.sh
---

## Decided
Release scripts capture command output into a variable and search that. A guard run at the start of a release rejects a pipe into a quiet grep in the shell scripts. The check after the Windows build also asks a few times.

## Tried and ruled out
A missing or late Windows upload: the zip was on the release before the check ran. The cause was the pipe: under pipefail the quiet grep leaves at the first match, gh dies writing the next line, and the pipeline reports failure although the file is there. 20 live tries showed nothing, 100 tries showed 9 false "missing", so a few passing tries prove nothing.

## Watch out
Adding more release files (the Linux packages) puts more lines after the match and makes this likelier. Other projects with the same release script shape have the same pipes.

In the code: scripts/release.sh (release_has, pending_run), scripts/check-shell-pipes.py, stopped release 3.7.38.
