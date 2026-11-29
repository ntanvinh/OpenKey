#!/bin/zsh
# Does VAir Browser's address field type in English, and does Vietnamese come back after it? Standalone: nothing is typed.
# VOK_PROBE_PID=<pid of a running VAir Browser> also asks what its focused field is (read-only).
set -eu
HERE=${0:A:h}
MAC=${HERE:h}/ModernKey
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
clang -fobjc-arc -Wall -Wextra -Wno-unused-parameter -I"$MAC" \
    -framework Cocoa -framework ApplicationServices "$MAC/EnglishField.m" \
    "$HERE/english_field_test.m" -o "$WORK/english_field_test"
"$WORK/english_field_test"
