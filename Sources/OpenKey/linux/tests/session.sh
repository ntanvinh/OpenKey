#!/bin/bash
#
# A desktop of its own for the end-to-end tests: a virtual screen, a message bus, a home folder, a window manager, a panel with a tray and
# IBus. Nothing of it touches the desktop of the person at the computer. Run as an ordinary user, inside the container of Dockerfile.
#
#   session.sh start [light|dark]     starts it all, VOpenKey AI is the input method
#   session.sh run <command...>       runs a command in it
#   session.sh stop
#
# VOK_SCREEN=1366x768 makes another size of screen.
#
STATE=/tmp/vok-e2e
ENV_FILE=$STATE/env

start() {
    stop
    rm -rf "$STATE" && mkdir -p "$STATE/home/.config/gtk-3.0" "$STATE/run" && chmod 700 "$STATE/run"
    export HOME=$STATE/home XDG_RUNTIME_DIR=$STATE/run DISPLAY=:77 LANG=vi_VN.UTF-8 NO_AT_BRIDGE=0
    export GTK_IM_MODULE=ibus QT_IM_MODULE=ibus XMODIFIERS=@im=ibus QT_QPA_PLATFORM=xcb XDG_SESSION_TYPE=x11
    unset WAYLAND_DISPLAY XDG_CURRENT_DESKTOP
    local theme=Adwaita prefer=0
    [ "$1" = dark ] && prefer=1
    printf '[Settings]\ngtk-theme-name=%s\ngtk-application-prefer-dark-theme=%s\ngtk-icon-theme-name=Adwaita\ngtk-font-name=Noto Sans 10\n' $theme $prefer > "$HOME/.config/gtk-3.0/settings.ini"
    Xvfb :77 -screen 0 "${VOK_SCREEN:-1400x1000}x24" >/dev/null 2>&1 &
    for i in $(seq 50); do xdpyinfo >/dev/null 2>&1 && break; sleep 0.1; done
    eval "$(dbus-launch --sh-syntax)"
    export DBUS_SESSION_BUS_ADDRESS
    export -p > "$ENV_FILE"
    setxkbmap us
    openbox >"$STATE/openbox.log" 2>&1 &
    printf 'test' | gnome-keyring-daemon --unlock --components=secrets >/dev/null 2>&1
    ibus-daemon --daemonize --xim --panel disable >"$STATE/ibus.log" 2>&1
    for i in $(seq 50); do ibus engine >/dev/null 2>&1 && break; sleep 0.1; done
    ibus engine vopenkey
    ibus engine
}

stop() {
    for name in vopenkey ibus-daemon openbox xfce4-panel gnome-keyring-d Xvfb dbus-daemon; do pkill -x -u "$(id -u)" "$name"; done
    sleep 0.5
    return 0
}

case "$1" in
    start) start "$2" ;;
    stop) stop ;;
    run) shift; . "$ENV_FILE"; exec "$@" ;;
    *) sed -n '3,11p' "$0"; exit 2 ;;
esac
