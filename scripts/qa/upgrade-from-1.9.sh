#!/bin/bash
# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# The upgrade from 1.9 in a real plasmashell: a scratch home holding a 1.9
# layout (upgrade/appletsrc-1.9: a panel with the old dev.xarbit.appgrid
# widget, its settings and shortcut, beside a clock), a KWin and a session bus
# of their own; your session and files are not touched. Uses the INSTALLED
# AppGrid: install the build to test first. Plasma runs the update script,
# the widget hands its settings to the launcher, the daemon starts; then
# the files are compared with what 1.9 had. Ends with PASS or the checks
# that failed.
#
# Usage: scripts/qa/upgrade-from-1.9.sh [out dir]
# Needs kwin_wayland, plasmashell, kactivitymanagerd and qdbus6.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
if [ "${1:-}" != --inside ]; then
    out=$(realpath -m "${1:-$(mktemp -d --suffix=-appgrid-upgrade)}")
    export UPGRADE_OUT=$out
    rm -rf "$out"; mkdir -p "$out"
    home=$(mktemp -d); mark=$(basename "$home")
    cleanup() {
        for dir in /proc/[0-9]*; do
            if { tr '\0' '\n' < "$dir/environ"; } 2>/dev/null | grep -qx "UPGRADE_MARK=$mark"; then kill "${dir#/proc/}" 2>/dev/null || true; fi
        done
        cp -r "$home/.config" "$out/config-after" 2>/dev/null || true
        cp -r "$home/.local/state" "$out/state-after" 2>/dev/null || true
        rm -rf "$home"
    }
    trap cleanup EXIT
    mkdir -p "$home"/.config "$home"/.cache "$home"/.local/share "$home"/.local/state; mkdir -m 700 "$home/run"
    cp "$HOME/.config/kdeglobals" "$home/.config/" 2>/dev/null || true
    cp "$here/upgrade/appletsrc-1.9" "$home/.config/plasma-org.kde.plasma.desktop-appletsrc"
    cp -r "$home/.config" "$out/config-before"
    env -u WAYLAND_DISPLAY -u DISPLAY -u DBUS_SESSION_BUS_ADDRESS -u LC_ALL \
        HOME="$home" XDG_CONFIG_HOME="$home/.config" XDG_CACHE_HOME="$home/.cache" XDG_DATA_HOME="$home/.local/share" \
        XDG_STATE_HOME="$home/.local/state" XDG_RUNTIME_DIR="$home/run" XDG_CURRENT_DESKTOP=KDE KDE_FULL_SESSION=true KDE_SESSION_VERSION=6 \
        DBUS_SYSTEM_BUS_ADDRESS=unix:path=/nonexistent/bus QT_FORCE_STDERR_LOGGING=1 LANG=C.UTF-8 UPGRADE_MARK="$mark" \
        UPGRADE_OUT="$out" timeout 120 dbus-run-session -- bash "$0" --inside > "$out/run.log" 2>&1 || echo "run failed: $out/run.log"
    cleanup
    trap - EXIT
    # What 1.9 had, where 2.0 should have it.
    rc=$out/config-after/plasma-org.kde.plasma.desktop-appletsrc
    fails=0
    check() { # <what> <command...>
        if "${@:2}" > /dev/null 2>&1; then echo "ok    $1"; else echo "FAIL  $1"; fails=$((fails + 1)); fi
    }
    check "the old widget id is gone" bash -c "! grep -qx 'plugin=dev.xarbit.appgrid' '$rc'"
    check "a Launcher widget took its place" grep -qx 'plugin=dev.xarbit.appgrid.launcher' "$rc"
    # The widget's id: the [Applets][<id>] group its plugin line is in.
    id=$(awk '/^\[Containments\]\[[0-9]+\]\[Applets\]\[[0-9]+\]$/ { split($0, part, /[][]+/); group = part[5] } /^plugin=dev\.xarbit\.appgrid\.launcher$/ { print group; exit }' "$rc")
    check "it is first in the panel, then the popup, then the clock" grep -qx "AppletOrder=$id;5;3" "$rc"
    check "the popup widget is still there, as it was" grep -qx 'plugin=dev.xarbit.appgrid.panel' "$rc"
    check "the popup keeps its own button" grep -qx 'icon=view-grid' "$rc"
    check "the Launcher widget keeps its own button" grep -qx 'icon=start-here-kde' "$rc"
    check "the buttons stay the widgets': none in the launcher's settings" bash -c "! grep -q '^icon=' '$out/config-after/appgridrc'"
    check "its settings came along" grep -qx 'gridColumns=7' "$rc"
    check "its shortcut came along" grep -q "^activate widget $id=Alt+F1," "$out/config-after/kglobalshortcutsrc"
    check "the launcher's settings: columns" grep -qx 'gridColumns=7' "$out/config-after/appgridrc"
    check "the launcher's settings: hidden apps" grep -qx 'hiddenApps=org.kde.kwrite.desktop' "$out/config-after/appgridrc"
    check "the launcher's settings: start with favorites is the start tab" grep -qx 'startTab=1' "$out/config-after/appgridrc"
    check "renamed: open on the active screen off is the panel's screen" grep -qx 'openOnScreen=1' "$out/config-after/appgridrc"
    check "renamed: no openOnActiveScreen left" bash -c "! grep -q '^openOnActiveScreen=' '$out/config-after/appgridrc'"
    check "old format: the header actions kept as 1.9 wrote them" grep -qx 'headerActions=lock:bar,shutdown:menu' "$out/config-after/appgridrc"
    check "gone: no dimBackground nor searchAll" bash -c "! grep -qE '^(dimBackground|searchAll)=' '$out/config-after/appgridrc'"
    check "the update script is remembered" grep -q 'dev.xarbit.appgrid-launcher-plugin-id.js' "$out/config-after/plasmashellrc"
    check "the daemon started" grep -qx 'daemon up' "$out/daemon"
    # Plasma keeps a placeholder for the old id until the script swaps it:
    # its one load error is expected.
    grep -iE 'appgrid|dev\.xarbit' "$out/plasmashell.log" | grep -v 'error when loading applet "dev.xarbit.appgrid"' > "$out/warnings" || true
    check "no other AppGrid warning in plasmashell's log" test ! -s "$out/warnings"
    [ "$fails" = 0 ] && echo PASS || echo "$fails failed: $out"
    exit 0
fi
out=$UPGRADE_OUT
kwin_wayland --virtual --width 1920 --height 1080 --no-lockscreen --socket wl-up > "$out/kwin.log" 2>&1 &
kwin=$!
for _ in $(seq 60); do [ -S "$XDG_RUNTIME_DIR/wl-up" ] && break; sleep 0.25; done
export WAYLAND_DISPLAY=wl-up QT_QPA_PLATFORM=wayland
dbus-update-activation-environment WAYLAND_DISPLAY QT_QPA_PLATFORM XDG_CURRENT_DESKTOP
for kamd in /usr/lib/kactivitymanagerd /usr/libexec/kactivitymanagerd; do [ -x "$kamd" ] && { "$kamd" > "$out/kamd.log" 2>&1 & break; }; done
for _ in $(seq 40); do qdbus6 org.kde.ActivityManager /ActivityManager/Activities CurrentActivity > /dev/null 2>&1 && break; sleep 0.25; done
plasmashell --no-respawn > "$out/plasmashell.log" 2>&1 &
shell=$!
sleep 30
qdbus6 org.kde.plasmashell /PlasmaShell org.kde.PlasmaShell.dumpCurrentLayoutJS > "$out/layout.js" 2>/dev/null || true
qdbus6 dev.xarbit.appgrid /Standalone org.freedesktop.DBus.Peer.Ping > /dev/null 2>&1 && echo "daemon up" > "$out/daemon" || echo "no daemon" > "$out/daemon"
qdbus6 org.kde.plasmashell /MainApplication quit || kill "$shell"
sleep 5
kill "$kwin" 2>/dev/null || true
wait
