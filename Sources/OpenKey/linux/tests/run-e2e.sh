#!/bin/bash
#
# Runs the end-to-end tests, each in a container of its own (no screen, keyboard or settings of the computer is used), all at the same time.
#
#   run-e2e.sh <image> <folder of the build> <folder for the pictures> [test...]
#
set -u
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../../../.." && pwd)
image=$1 build=$(cd "$2" && pwd) out=$3
shift 3
mkdir -p "$out" && chmod 777 "$out" 2>/dev/null
out=$(cd "$out" && pwd)
[ $# -gt 0 ] || set -- $(cd "$here" && ls test_*.py)
chrome=()
[ -d /opt/google/chrome ] && chrome=(-v /opt/google/chrome:/opt/google/chrome:ro)

one() {
    timeout 240 docker run --rm --init --memory 4g --cpus 3 --shm-size 512m --name "vok-e2e-${1%.py}-$$" -v "$root:/src:ro" -v "$build:/build:ro" \
        -v "$out:/out" "${chrome[@]}" -e PYTHONDONTWRITEBYTECODE=1 -e THEME="${THEME:-light}" -e ASAN_OPTIONS -e UBSAN_OPTIONS -e VOK_SCREEN="${VOK_SCREEN:-1400x1000}" "$image" bash -c "
        install -m755 /build/vopenkey /usr/bin/vopenkey
        install -D -m644 /build/vopenkey.xml /usr/share/ibus/component/vopenkey.xml
        install -D -m644 /src/Sources/OpenKey/linux/data/vn.io.lssoft.vopenkey.desktop /usr/share/applications/vn.io.lssoft.vopenkey.desktop
        install -D -m644 /src/Sources/OpenKey/linux/data/icons/vopenkey.png /usr/share/icons/hicolor/256x256/apps/vopenkey.png
        gtk-update-icon-cache -qf /usr/share/icons/hicolor
        cd /src/Sources/OpenKey/linux/tests
        case $1 in test_updater.py|test_local_ai.py) ./fake-github.sh ;; esac
        su tester -c './session.sh start \$THEME >/dev/null 2>&1; ./session.sh run timeout 200 python3 $1'" >"$out/${1%.py}.log" 2>&1
}

pids=()
for test in "$@"; do one "$test" & pids+=($!); done
status=0
for i in "${!pids[@]}"; do
    wait "${pids[$i]}" || status=1
    log="$out/$(basename "${@:$((i + 1)):1}" .py).log"
    echo "== $(basename "$log" .log)"
    grep -vE '^ok ' "$log" | tail -${LINES_SHOWN:-60}
done
exit $status
