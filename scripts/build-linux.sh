#!/bin/bash
# Builds the Linux app and its package, dist/VOpenKey-<version>-linux-<architecture>.deb. Runs on Ubuntu 24.04 or a system made from it
# (or in the container of Sources/OpenKey/linux/tests/Dockerfile): the package needs the libraries of the system it was built on, or newer.
#   scripts/build-linux.sh [output folder] [build folder]
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT="${1:-$ROOT/dist}"
BUILD="${2:-$(mktemp -d)}"
[ "$(uname)" = Linux ] || { echo "error: run this on Linux" >&2; exit 1; }

mkdir -p "$OUT" "$BUILD"
cmake -S "$ROOT/Sources/OpenKey/linux" -B "$BUILD" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr >/dev/null
make -C "$BUILD" -j"$(nproc)" >"$BUILD/make.log" 2>&1 || { tail -30 "$BUILD/make.log" >&2; exit 1; }

version="$("$BUILD/vopenkey" --version | awk '{ print $NF }')"
arch="$(dpkg --print-architecture)"
stage="$BUILD/package"
rm -rf "$stage"
umask 022
make -C "$BUILD" install DESTDIR="$stage" >/dev/null
strip --strip-unneeded "$stage/usr/bin/vopenkey"

doc="$stage/usr/share/doc/vopenkey"
mkdir -p "$doc" "$stage/DEBIAN" "$stage/usr/share/man/man1"
cat > "$doc/copyright" <<END
Format: https://www.debian.org/doc/packaging-manuals/copyright-format/1.0/
Upstream-Name: VOpenKey AI
Source: https://github.com/ntanvinh/OpenKey

Files: *
Copyright: 2019 Mai Vu Tuyen
           2026 LSSoft
License: GPL-3
 On Debian systems the text of the licence is in /usr/share/common-licenses/GPL-3.
END
printf 'vopenkey (%s) stable; urgency=medium\n\n  * See https://github.com/ntanvinh/OpenKey/releases/tag/v%s\n\n -- LSSoft <lssoft.adm@gmail.com>  %s\n' \
    "$version" "$version" "$(date -R)" | gzip -9n > "$doc/changelog.gz"
gzip -9n > "$stage/usr/share/man/man1/vopenkey.1.gz" < "$ROOT/Sources/OpenKey/linux/data/vopenkey.1"

# the libraries it is linked with, by the names of their packages
mkdir -p "$BUILD/debian" && : > "$BUILD/debian/control"
libraries="$(cd "$BUILD" && dpkg-shlibdeps -O "$stage/usr/bin/vopenkey" 2>/dev/null | sed 's/^shlibs:Depends=//')"
cat > "$stage/DEBIAN/control" <<END
Package: vopenkey
Version: $version
Architecture: $arch
Maintainer: LSSoft <lssoft.adm@gmail.com>
Installed-Size: $(du -sk "$stage/usr" | cut -f1)
Depends: $libraries, ibus (>= 1.5.27), zstd
Recommends: ibus-gtk3, ibus-gtk4, gnome-keyring | kwalletmanager, speech-dispatcher
Section: utils
Priority: optional
Homepage: https://github.com/ntanvinh/OpenKey
Description: Vietnamese input method with suggestions, a dictionary and AI
 VOpenKey AI types Vietnamese with Telex or VNI in any program, through IBus.
 It suggests words, replaces abbreviations, keeps snippets, changes the case
 of selected text, looks words up in offline dictionaries, and writes or
 translates text with the AI service you choose.
END
file="$OUT/VOpenKey-$version-linux-$arch.deb"
dpkg-deb --root-owner-group --build "$stage" "$file" >/dev/null
echo "$file"
