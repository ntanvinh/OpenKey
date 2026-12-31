#!/usr/bin/env python3
"""Rejects "something | grep -q" in the shell scripts.

The scripts run under pipefail: grep -q leaves at its first match, the writer dies of SIGPIPE when it writes again, and the
pipeline fails although the text was found. It happens only sometimes, so it passes every try and stops a release later
(3.7.38). Write it as: grep -q "pattern" <<< "$text"
"""
import pathlib
import re
import sys

PIPE = re.compile(r"(?<!\|)\|&?\s*[ef]?grep\s+(?:-[A-Za-z]+\s+)*?(?:-[A-Za-z]*q[A-Za-z]*|--quiet|--silent)(?=\s|$)")


def main() -> int:
    root = pathlib.Path(__file__).resolve().parent
    found = 0
    for script in sorted(root.glob("*.sh")):
        # a line that ends with "|" or "\" goes on: join it with the next one
        text = re.sub(r"(\|)[ \t]*\n\s*|\\\n\s*", lambda m: (m.group(1) or "") + " ", script.read_text(encoding="utf-8"))
        for line in text.splitlines():
            if not line.lstrip().startswith("#") and PIPE.search(line):
                print(f"scripts/{script.name}: {line.strip()}")
                found += 1
    if found:
        print(f"{found} pipe(s) into grep -q: read the output first, then grep -q ... <<< \"$text\"")
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main())
