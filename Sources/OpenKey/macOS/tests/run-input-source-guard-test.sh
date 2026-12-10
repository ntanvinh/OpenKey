#!/bin/zsh
# InputSourceGuard keeps macOS on ABC while VOpenKey AI types Vietnamese, but not while secure input is on. Standalone: the input sources
# are faked (the real input source of the Mac is never touched), SecureInputMonitor is a stand-in, nothing is shown.
#
#   Sources/OpenKey/macOS/tests/run-input-source-guard-test.sh
set -eu
HERE=${0:A:h}
MAC=${HERE:h}/ModernKey
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
clang -fobjc-arc -Wall -Wextra -Wno-unused-parameter -Wno-nullability-completeness \
    -DTISCopyCurrentKeyboardInputSource=FakeCurrentSource -DTISCreateInputSourceList=FakeSourceList \
    -DTISSelectInputSource=FakeSelectSource -DTISGetInputSourceProperty=FakeSourceProperty \
    -DTISCreateASCIICapableInputSourceList=FakeASCIIList -I"$MAC" \
    -framework Cocoa -framework Carbon "$MAC/InputSourceGuard.m" "$HERE/input_source_guard_test.m" -o "$WORK/input_source_guard_test"
"$WORK/input_source_guard_test"
