#!/bin/zsh
# The first window (PermissionWindowController) and AppPermissions: only Accessibility is waited for. Needs the Xcode command line tools.
# Nothing is asked of macOS (the permission calls are stand-ins), nothing is shown on the screen, no keyboard hook is made: it can run
# while somebody works on the Mac. Give a folder to also get pictures of the window.
#
#   Sources/OpenKey/macOS/tests/run-permission-window-test.sh [folder for pictures]
set -eu
HERE=${0:A:h}
MAC=${HERE:h}/ModernKey
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
cd "$WORK"

FAKES=(-DAXIsProcessTrusted=FakeTrusted -DCGPreflightListenEventAccess=FakeListen -DCGRequestListenEventAccess=FakeListenRequest)
clang -fobjc-arc -Wall -g $FAKES -I"$MAC" -c "$MAC/AppPermissions.m" -o AppPermissions.o
clang -fobjc-arc -Wall -g $FAKES -I"$MAC" -c "$MAC/PermissionWindowController.m" -o PermissionWindowController.o
clang -fobjc-arc -Wall -g -I"$MAC" -c "$MAC/VOKUI.m" -o VOKUI.o
clang -fobjc-arc -Wall -g -I"$MAC" -c "$HERE/permission_window_test.m" -o permission_window_test.o
clang -framework Cocoa permission_window_test.o AppPermissions.o PermissionWindowController.o VOKUI.o -o permission_window_test

# in the background with a time limit, like the other window tests: a crashed AppKit process can hang a pipe
nohup ./permission_window_test ${1:+"$1"} > output.txt 2>&1 &
TEST=$!
for i in {1..120}; do
    kill -0 $TEST 2>/dev/null || break
    sleep 0.5
done
kill $TEST 2>/dev/null || true
cat output.txt
grep -q "ALL OK" output.txt
