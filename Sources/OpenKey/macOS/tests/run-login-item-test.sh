#!/bin/zsh
# The LaunchAgent that opens the app at login on macOS 12 (LoginItem.m). Needs the Xcode command line tools.
# Works in a temporary folder: the person's ~/Library/LaunchAgents and login items are not touched.
#
#   Sources/OpenKey/macOS/tests/run-login-item-test.sh
set -eu
HERE=${0:A:h}
MAC=${HERE:h}/ModernKey
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
cd "$WORK"

clang -fobjc-arc -Wall -Wextra -Werror=unguarded-availability-new -mmacosx-version-min=12.0 -g -I"$MAC" -c "$MAC/LoginItem.m" -o LoginItem.o
clang -fobjc-arc -Wall -Wextra -mmacosx-version-min=12.0 -g -I"$MAC" -c "$HERE/login_item_test.m" -o login_item_test.o
clang -mmacosx-version-min=12.0 -framework Foundation -weak_framework ServiceManagement login_item_test.o LoginItem.o -o login_item_test
./login_item_test
