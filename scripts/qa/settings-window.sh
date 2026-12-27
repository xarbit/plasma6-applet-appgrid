#!/bin/bash
# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# The settings window driven page by page, at three sizes, in a KWin and on
# a session bus of their own, with a copy of your settings and your widget
# style (kdeglobals: Union or Breeze); your session is not touched. Prints
# every warning from AppGrid's own QML, counted, and the run's log.
#
# Usage: scripts/qa/settings-window.sh <appgrid binary> [out dir]
# Needs kwin_wayland and g++.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
bin=$(realpath "$1")
if [ "${2:-}" != --inside ]; then
    out=$(realpath -m "${2:-$(mktemp -d --suffix=-appgrid-settings)}")
    # Only an empty folder or an earlier run's (its run.log) is cleared: a
    # mistyped path is not emptied (review 2026-12-27, R2-MIS).
    if [ -n "$(ls -A "$out" 2>/dev/null)" ] && [ ! -e "$out/run.log" ]; then
        echo "not an earlier run's folder, left alone: $out" >&2
        exit 1
    fi
    rm -rf "$out"; mkdir -p "$out"
    g++ -std=c++20 -shared -fPIC -O1 "$here/settings-probe.cpp" -o "$out/settings-probe.so" $(pkg-config --cflags --libs Qt6Quick)
    home=$(mktemp -d); mark=$(basename "$home")
    cleanup() {
        for dir in /proc/[0-9]*; do
            if { tr '\0' '\n' < "$dir/environ"; } 2>/dev/null | grep -qx "CFGPROBE_MARK=$mark"; then kill "${dir#/proc/}" 2>/dev/null || true; fi
        done
        rm -rf "$home"
    }
    trap cleanup EXIT
    mkdir -p "$home"/.config "$home"/.cache "$home"/.local/share "$home"/.local/state; mkdir -m 700 "$home/run"
    for f in appgridrc appgridstaterc kdeglobals kdedefaults plasmarc krunnerrc; do cp -r "$HOME/.config/$f" "$home/.config/" 2>/dev/null || true; done
    cp "$HOME/.local/state/appgridstaterc" "$home/.local/state/" 2>/dev/null || true
    for d in applications desktop-directories plasma; do cp -r "$HOME/.local/share/$d" "$home/.local/share/" 2>/dev/null || true; done
    ln -s "$HOME/.local/share/icons" "$home/.local/share/icons"
    env -u WAYLAND_DISPLAY -u DISPLAY -u DBUS_SESSION_BUS_ADDRESS -u LC_ALL \
        HOME="$home" XDG_CONFIG_HOME="$home/.config" XDG_CACHE_HOME="$home/.cache" XDG_DATA_HOME="$home/.local/share" \
        XDG_STATE_HOME="$home/.local/state" XDG_RUNTIME_DIR="$home/run" XDG_CURRENT_DESKTOP=KDE KDE_FULL_SESSION=true KDE_SESSION_VERSION=6 \
        DBUS_SYSTEM_BUS_ADDRESS=unix:path=/nonexistent/bus QT_FORCE_STDERR_LOGGING=1 LANG=C.UTF-8 CFGPROBE_MARK="$mark" \
        CFGPROBE_OUT="$out" timeout 150 dbus-run-session -- bash "$0" "$bin" --inside > "$out/run.log" 2>&1 || echo "run failed: $out/run.log"
    status=0
    grep -q "CFGPROBE done" "$out/settings.log" || { echo "the walk did not finish: $out/settings.log"; status=1; }
    echo "AppGrid's warnings (none is the aim):"
    grep -E "qrc:/qt/qml/appgrid|Binding loop" "$out/settings.log" | sed -E 's/:[0-9]+:[0-9]+:/:/' | sort | uniq -c || true
    echo "all of it: $out/settings.log"
    # A walk that did not finish fails, for whatever runs this (review
    # 2026-12-27, R4-MIS); warnings are reported, not failed on.
    exit "$status"
fi
out=$CFGPROBE_OUT
kwin_wayland --virtual --width 2560 --height 1440 --no-lockscreen --socket wl-cfg > "$out/kwin.log" 2>&1 &
kwin=$!
# Ended by its PID however this script ends: kwin_wayland has cap_sys_nice,
# its environment cannot be read, so the outer run's mark never finds it
# (review 2026-12-27, G1-DS, R1-MIS).
trap 'kill "$kwin" 2>/dev/null || true' EXIT
for _ in $(seq 60); do [ -S "$XDG_RUNTIME_DIR/wl-cfg" ] && break; sleep 0.25; done
export WAYLAND_DISPLAY=wl-cfg QT_QPA_PLATFORM=wayland
LD_PRELOAD="$out/settings-probe.so" timeout 120 "$bin" --configure > "$out/settings.log" 2>&1 || true
kill "$kwin" 2>/dev/null || true
wait
