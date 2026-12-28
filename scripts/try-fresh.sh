#!/bin/bash
# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# AppGrid as a new user meets it: in a KWin window of its own, with an empty
# home (no favourites, no use, no settings - only the system's default apps),
# on a bus of its own with its own kactivitymanagerd. Your session, settings
# and KActivities history are not touched. Close the KWin window (or Ctrl+C
# here) to end it; everything it made is removed.
#
#   scripts/try-fresh.sh [appgrid binary]        (default: build-ci/bin/appgrid)
#   MY_APPS=1 scripts/try-fresh.sh               also your ~/.local apps
#
# There are no global shortcuts in it: press Enter in the terminal to open
# the launcher again.
#
# Needs kwin_wayland and dbus-run-session.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
if [ "${1:-}" != --inside ]; then
    bin=$(realpath "${1:-$here/../build-ci/bin/appgrid}")
    [ -x "$bin" ] || { echo "no appgrid binary: $bin" >&2; exit 1; }
    home=$(mktemp -d --suffix=-appgrid-fresh); mark=$(basename "$home")
    cleanup() {
        # The bus's services (kactivitymanagerd, portals) outlive it: end
        # every process this run started, by its mark.
        for dir in /proc/[0-9]*; do
            if { tr '\0' '\n' < "$dir/environ"; } 2>/dev/null | grep -qx "FRESH_MARK=$mark"; then kill "${dir#/proc/}" 2>/dev/null || true; fi
        done
        rm -rf "$home"
    }
    trap cleanup EXIT
    mkdir -p "$home"/.config "$home"/.cache "$home"/.local/share "$home"/.local/state; mkdir -m 700 "$home/run"
    if [ -n "${MY_APPS:-}" ]; then
        ln -s "$HOME/.local/share/applications" "$home/.local/share/applications"
    fi
    # The look of your desktop (theme, icons, fonts), nothing else of yours.
    cp "$HOME/.config/kdeglobals" "$home/.config/" 2>/dev/null || true
    sed -i '/^\[General\]/,/^\[/{/^TerminalApplication=/d;/^TerminalService=/d}' "$home/.config/kdeglobals" 2>/dev/null || true
    env -u WAYLAND_DISPLAY -u DISPLAY -u DBUS_SESSION_BUS_ADDRESS \
        HOME="$home" XDG_CONFIG_HOME="$home/.config" XDG_CACHE_HOME="$home/.cache" XDG_DATA_HOME="$home/.local/share" \
        XDG_STATE_HOME="$home/.local/state" XDG_RUNTIME_DIR="$home/run" XDG_CURRENT_DESKTOP=KDE KDE_FULL_SESSION=true KDE_SESSION_VERSION=6 \
        DBUS_SYSTEM_BUS_ADDRESS=unix:path=/nonexistent/bus FRESH_MARK="$mark" HOST_WAYLAND="${WAYLAND_DISPLAY:-wayland-0}" \
        HOST_RUNTIME="${XDG_RUNTIME_DIR:-/run/user/$(id -u)}" FRESH_BIN="$bin" \
        dbus-run-session -- bash "$0" --inside
    exit 0
fi
# Inside: a nested KWin, a window on your desktop, then the launcher in it.
ln -sf "$HOST_RUNTIME/$HOST_WAYLAND" "$XDG_RUNTIME_DIR/$HOST_WAYLAND"
WAYLAND_DISPLAY=$HOST_WAYLAND kwin_wayland --width 1600 --height 1000 --no-lockscreen --socket wl-fresh 2> "$HOME/kwin.log" &
kwin=$!
trap 'kill "$kwin" 2>/dev/null || true' EXIT
for _ in $(seq 60); do [ -S "$XDG_RUNTIME_DIR/wl-fresh" ] && break; sleep 0.25; done
export WAYLAND_DISPLAY=wl-fresh QT_QPA_PLATFORM=wayland
dbus-update-activation-environment WAYLAND_DISPLAY QT_QPA_PLATFORM XDG_CURRENT_DESKTOP
"$FRESH_BIN" --daemon 2> "$HOME/appgrid.log" &
sleep 2
"$FRESH_BIN" || true
# No global shortcuts in a session of its own: Enter here opens it again.
echo "AppGrid runs in the KWin window. Enter here opens it again; Ctrl+C or closing the window ends it."
while kill -0 "$kwin" 2>/dev/null; do
    if read -r -t 1 _; then
        "$FRESH_BIN" || true
    fi
done
