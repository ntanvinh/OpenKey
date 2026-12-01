#!/usr/bin/env python3
"""Checks that every SF Symbol the macOS app names exists on the oldest macOS it runs on.

A symbol name macOS does not know gives no picture and no error: the place just stays empty (a button without its icon, a blank tile).
The compiler cannot see it, so this reads the names from the sources and looks them up in the list of the symbols and the macOS that
brought each one, which every Mac has (CoreGlyphs.bundle/name_availability.plist). A name newer than MACOSX_DEPLOYMENT_TARGET must have an
older stand-in in OlderSymbol() of VOKUI.m, and that stand-in must itself be old enough.

    python3 scripts/check-sf-symbols.py
"""
import plistlib
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MAC = ROOT / "Sources/OpenKey/macOS"
SOURCES = MAC / "ModernKey"
PROJECT = MAC / "OpenKey.xcodeproj/project.pbxproj"
VOKUI = SOURCES / "VOKUI.m"
AVAILABILITY = Path("/System/Library/CoreServices/CoreGlyphs.bundle/Contents/Resources/name_availability.plist")


def version(text):
    return tuple(int(part) for part in str(text).split("."))


def main():
    if not AVAILABILITY.exists():
        print(f"check-sf-symbols: {AVAILABILITY} is missing, cannot check (needs macOS 13 or later)")
        return 0
    with AVAILABILITY.open("rb") as handle:
        table = plistlib.load(handle)
    symbols, releases = table["symbols"], table["year_to_release"]

    def since(name):
        return version(releases[symbols[name]]["macOS"])

    targets = {version(v) for v in re.findall(r"MACOSX_DEPLOYMENT_TARGET = ([0-9.]+);", PROJECT.read_text())}
    if not targets:
        print("check-sf-symbols: no MACOSX_DEPLOYMENT_TARGET in the project")
        return 1
    oldest = min(targets)

    vokui = VOKUI.read_text()
    block = re.search(r"OlderSymbol\(NSString\* name\).*?\n}\n", vokui, re.S)
    older = dict(re.findall(r'@"([^"]+)"\s*:\s*@"([^"]+)"', block.group(0))) if block else {}

    used = {}
    for path in sorted(SOURCES.rglob("*")):
        if path.suffix not in (".m", ".mm", ".h"):
            continue
        for number, line in enumerate(path.read_text(errors="replace").splitlines(), 1):
            for name in re.findall(r'@"([a-z0-9]+(?:\.[a-z0-9]+)*)"', line):
                if name in symbols and not (path == VOKUI and name in older):
                    used.setdefault(name, f"{path.relative_to(ROOT)}:{number}")

    problems = []
    for name, where in sorted(used.items()):
        if since(name) <= oldest:
            continue
        stand_in = older.get(name)
        if stand_in is None:
            problems.append(f"{where}: '{name}' needs macOS {'.'.join(map(str, since(name)))}, add an older stand-in to OlderSymbol() in VOKUI.m")
        elif stand_in not in symbols or since(stand_in) > oldest:
            problems.append(f"VOKUI.m: the stand-in '{stand_in}' for '{name}' is not on macOS {'.'.join(map(str, oldest))} either")
    for problem in problems:
        print(problem)
    print(f"check-sf-symbols: {len(used)} symbols, oldest macOS {'.'.join(map(str, oldest))}: "
          + ("OK" if not problems else f"{len(problems)} problem(s)"))
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
