#!/bin/bash
# BACKUP (trial) build of the Windows version, for when GitHub does not run Actions (owner's decision, 2026-12-24: releases stay on GitHub), on the Linux PC "pc-mint" over SSH, without GitHub Actions and without Visual Studio.
#
#   scripts/build-windows-remote.sh     makes dist/windows-trial/VOpenKey-<version>-Windows-TRIAL.zip (+ .sha256)
#
# It compiles the files as they are in this folder now (committed or not) with llvm-mingw (clang) for x64 and x86, links the resources and
# checks the three programs. Nothing is published: release.sh does not use it, a release still takes its Windows zip from
# .github/workflows/release-windows.yml (Visual Studio). Typing cannot be tested on Linux: try the zip on a real Windows machine first
# (scripts/windows-ui-test.ps1, then by hand) before this build replaces the other one.
#
# Why SSH and not a GitHub runner on that PC: this repository is public, and a self-hosted runner of a public repository lets strangers run
# code on the PC.
# WINDOWS_BUILD_HOST picks another SSH host. It needs docker, the image below and the compiler in ~/ci-cache.
set -euo pipefail
source "$(dirname "$0")/common.sh"

HOST="${WINDOWS_BUILD_HOST:-pc-mint}"
IMAGE="electronuserland/builder:22-wine"
COMPILER="llvm-mingw-20261215-ucrt-ubuntu-22.04-x86_64"
SSH=(ssh -o BatchMode=yes -o ConnectTimeout=10 -o ServerAliveInterval=15 -o ServerAliveCountMax=8 "$HOST")
RC="$ROOT/Sources/OpenKey/win32/OpenKey/OpenKey/OpenKey.rc"
VERSION="$(sed -nE 's/^ *FILEVERSION +([0-9]+),([0-9]+),([0-9]+),.*/\1.\2.\3/p' "$RC" | head -1)"
[[ "$VERSION" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || die "no FILEVERSION in $RC"

"${SSH[@]}" "test -d ~/ci-cache/$COMPILER && docker image inspect $IMAGE >/dev/null" \
    || die "$HOST does not answer, or it lacks ~/ci-cache/$COMPILER or the docker image $IMAGE"

RUN="vopenkey-$(date +%Y%m%d-%H%M%S)-$$"
REMOTE="ci-cache/$RUN"
cleanup() { "${SSH[@]}" "rm -rf ~/ci-cache/$RUN" >/dev/null 2>&1 || warn "could not remove ~/$REMOTE on $HOST"; }
trap cleanup EXIT

say "Copying the sources of VOpenKey $VERSION to $HOST"
"${SSH[@]}" "mkdir -p ~/$REMOTE"
# --no-xattrs/COPYFILE_DISABLE: no macOS metadata files among the sources
( cd "$ROOT" && COPYFILE_DISABLE=1 tar --no-xattrs -czf - LICENSE scripts/build-windows-container.sh \
    Sources/OpenKey/engine Sources/OpenKey/win32 ) | "${SSH[@]}" "tar -xzf - -C ~/$REMOTE"

say "Building x64 and x86 (one build at a time on that PC, so this may wait for another one)"
"${SSH[@]}" "docker run --rm --user 1000:1000 --memory 4g --cpus 6 -v \$HOME/ci-cache:/ci-cache $IMAGE \
    flock -w 3600 /ci-cache/.build.lock bash /ci-cache/$RUN/scripts/build-windows-container.sh /ci-cache/$COMPILER $VERSION" >&2 \
    || die "the Windows build failed, see above"

NAME="$APP_NAME-$VERSION-Windows-TRIAL"
OUT="$ROOT/dist/windows-trial"
mkdir -p "$OUT"
rm -rf "${OUT:?}/$NAME" "$OUT/$NAME.zip" "$OUT/$NAME.zip.sha256"
mkdir "$OUT/$NAME"
"${SSH[@]}" "tar -cf - -C ~/$REMOTE/out ." | tar -xf - -C "$OUT/$NAME"
for f in OpenKey64.exe OpenKey32.exe OpenKeyUpdate.exe LICENSE; do [ -s "$OUT/$NAME/$f" ] || die "$f did not come back from $HOST"; done
( cd "$OUT/$NAME" && zip -q -X "../$NAME.zip" OpenKey64.exe OpenKey32.exe OpenKeyUpdate.exe LICENSE )
( cd "$OUT" && shasum -a 256 "$NAME.zip" > "$NAME.zip.sha256" )
say "Done. A trial: not signed, not published, typing not tested"
echo "$OUT/$NAME.zip"
