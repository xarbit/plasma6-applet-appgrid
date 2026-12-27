#!/bin/bash
# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# What the appgrid daemon's memory goes to, phase by phase (docs/memory.md).
# Runs a built daemon in a KWin of its own, on a private bus, with a copy of
# your settings and apps: your session and your files are not touched (your icon themes and
# Flatpak exports are linked in, read only, so the apps look as they do).
#
# Usage: scripts/memory/measure.sh <appgrid binary> [scenario] [out dir]
#   scenario   a file of scenarios/ without .sh: open (1 min, the default),
#              type (1 min), walk (4 min), views (1 min),
#              search (2 min), long (4 min), settings (2 min),
#              recents (1 min: the grid's place frame by frame, with
#              EXTRA=STAYTOP=1 CONFIG=showRecentApps=true)
#   CONFIG     environment: "key=value" added to appgridrc, e.g. iconShadow=false
#   EXTRA      environment: variables for the daemon, e.g. MALLOC_ARENA_MAX=1
#   PRELOAD    environment: more libraries to preload, e.g. alloctrack.so (built
#              here when it is named) for the walk scenario's callers
# Needs kwin_wayland, qdbus6 and g++.
# Compare two builds on the same day: an update of Qt or Mesa moves the figures.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)

if [ "${1:-}" != --inside ]; then
    bin=$(realpath "${1:?usage: measure.sh <appgrid binary> [scenario] [out dir]}")
    scenario=${2:-open}
    [ -f "$here/scenarios/$scenario.sh" ] || { echo "no scenario $scenario" >&2; exit 1; }
    out=${3:-$(mktemp -d --suffix=-appgrid-memory)}
    mkdir -p "$out"
    out=$(realpath "$out")
    home=$(mktemp -d)
    mark=$(basename "$home")
    # What D-Bus started in there outlives its bus: ended by the mark alone.
    cleanup() {
        for dir in /proc/[0-9]*; do
            if { tr '\0' '\n' < "$dir/environ"; } 2>/dev/null | grep -qx "APPGRID_MEASURE=$mark"; then
                kill "${dir#/proc/}" 2>/dev/null || true
            fi
        done
        rm -rf "$home"
    }
    trap cleanup EXIT
    mkdir -p "$home"/.config "$home"/.cache "$home"/.local/share "$home"/.local/state
    mkdir -m 700 "$home/run"
    read -ra flags <<< "$(pkg-config --cflags --libs Qt6Quick)"
    g++ -std=c++20 -shared -fPIC -O1 "$here/probe.cpp" -o "$home/probe.so" "${flags[@]}"
    if [ "${PRELOAD:-}" = alloctrack.so ]; then
        gcc -std=c11 -O2 -fPIC -shared -fno-omit-frame-pointer "$here/alloctrack.c" -o "$home/alloctrack.so"
        PRELOAD="$home/alloctrack.so"
    fi
    for f in appgridrc kdeglobals kdedefaults plasmarc krunnerrc kactivitymanagerd-statsrc; do
        cp -r "$HOME/.config/$f" "$home/.config/" 2>/dev/null || true
    done
    for d in appgrid applications desktop-directories dev.xarbit.appgrid kactivitymanagerd plasma; do
        cp -r "$HOME/.local/share/$d" "$home/.local/share/" 2>/dev/null || true
    done
    for d in icons flatpak; do
        ln -s "$HOME/.local/share/$d" "$home/.local/share/$d"
    done
    # Cold, AppStream would compile its catalogue in the daemon.
    for c in icon-cache.kcache appstream mesa_shader_cache; do
        cp -r "$HOME/.cache/$c" "$home/.cache/" 2>/dev/null || true
    done
    if [ -n "${CONFIG:-}" ]; then
        printf '[General]\n%s\n' "$CONFIG" >> "$home/.config/appgridrc"
    fi
    env -u WAYLAND_DISPLAY -u DISPLAY -u DBUS_SESSION_BUS_ADDRESS -u LC_ALL \
        HOME="$home" XDG_CONFIG_HOME="$home/.config" XDG_CACHE_HOME="$home/.cache" \
        XDG_DATA_HOME="$home/.local/share" XDG_STATE_HOME="$home/.local/state" \
        XDG_RUNTIME_DIR="$home/run" XDG_CURRENT_DESKTOP=KDE KDE_FULL_SESSION=true KDE_SESSION_VERSION=6 \
        DBUS_SYSTEM_BUS_ADDRESS=unix:path=/nonexistent/bus QT_FORCE_STDERR_LOGGING=1 LANG=C.UTF-8 \
        APPGRID_MEASURE="$mark" PROBE_COMMAND="$home/command" PROBE_OUT="$out" \
        timeout 400 dbus-run-session -- bash "$here/measure.sh" --inside "$bin" "$scenario" > "$out/run.log" 2>&1 || echo "the run failed: $out/run.log" >&2
    python3 "$here/report.py" "$out"
    grep "^PROBE frame" "$out/daemon.log" || true
    echo "all of it: $out"
    exit 0
fi

# Inside: the private session.
bin=$2
scenario=$3
kwin_wayland --virtual --width 2560 --height 1440 --no-lockscreen --socket wl-memory > "$PROBE_OUT/kwin.log" 2>&1 &
kwin=$!
# Ended by its PID however this script ends: kwin_wayland has cap_sys_nice,
# its environment cannot be read, so the outer run's mark never finds it
# (review 2026-12-27, G1-DS, R1-MIS).
trap 'kill "$kwin" 2>/dev/null || true' EXIT
for _ in $(seq 60); do
    [ -S "$XDG_RUNTIME_DIR/wl-memory" ] && break
    sleep 0.25
done
export WAYLAND_DISPLAY=wl-memory QT_QPA_PLATFORM=wayland
dbus-update-activation-environment WAYLAND_DISPLAY QT_QPA_PLATFORM
read -ra extra <<< "${EXTRA:-}"
env "${extra[@]}" LD_PRELOAD="$HOME/probe.so${PRELOAD:+ $PRELOAD}" "$bin" --daemon > "$PROBE_OUT/daemon.log" 2>&1 &
daemon=$!

# What a scenario is written in.
probe() { # <command> [seconds to wait after it]
    echo "$1" > "$PROBE_COMMAND.new"
    mv "$PROBE_COMMAND.new" "$PROBE_COMMAND"
    for _ in $(seq 50); do
        [ -e "$PROBE_COMMAND" ] || break
        sleep 0.1
    done
    sleep "${2:-0.5}"
}
launcher() { # Toggle, Hide, Configure
    qdbus6 dev.xarbit.appgrid /Standalone "$1" || true
}
hidden() { # until after the trim (MemoryTrim::AfterHideMs)
    launcher Hide
    sleep 13
}
# shellcheck source=/dev/null
source "$here/scenarios/$scenario.sh"
kill "$daemon" "$kwin"
wait
