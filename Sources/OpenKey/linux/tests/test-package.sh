#!/bin/bash
# In a container, as root: installs the package, types with the program that was installed, removes it.   test-package.sh <package.deb>
set -u
[ -f /.dockerenv ] || { echo "only in a container" >&2; exit 1; }
here=$(cd "$(dirname "$0")" && pwd)
status=0
ok() { if [ "$2" = "$3" ]; then echo "ok   $1"; else echo "FAIL $1: got '$2', want '$3'"; status=1; fi; }
dpkg-deb -f "$1" Version Depends
lintian --no-tag-display-limit "$1"; ok "lintian has no errors" "$(lintian "$1" 2>&1 | grep -c '^E:')" 0
dpkg -i "$1" >/tmp/install.log 2>&1; ok "it installs" $? 0
ok "the desktop file is valid" "$(desktop-file-validate /usr/share/applications/vn.io.lssoft.vopenkey.desktop 2>&1)" ""
ok "IBus knows it" "$(su tester -c 'ibus read-cache --system 2>/dev/null; /usr/libexec/ibus-memconf --help >/dev/null 2>&1; ls /usr/share/ibus/component/vopenkey.xml')" /usr/share/ibus/component/vopenkey.xml
cd "$here"
su tester -c './session.sh start >/dev/null 2>&1; PYTHONDONTWRITEBYTECODE=1 ./session.sh run timeout 120 python3 test_typing.py' | tail -3
ok "typing with it" "${PIPESTATUS[0]}" 0
su tester -c './session.sh stop' 2>/dev/null
files=$(dpkg -L vopenkey | grep -v '/$')
dpkg -r vopenkey >/dev/null 2>&1; ok "it is removed" $? 0
left=""; for file in $files; do [ -f "$file" ] && left="$left $file"; done
ok "nothing is left" "$left" ""
exit $status
