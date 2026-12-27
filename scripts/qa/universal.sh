#!/bin/bash
# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# The universal package end to end, in a scratch home, a KWin and a session
# bus of their own: install.py installs it into ~/.local, a real plasmashell
# loads both widgets from there, the daemon and the settings start from
# there, and uninstall.py takes all of it away again. Your session and
# files are not touched.
#
# This machine may have AppGrid installed from a package too. So that the
# run cannot use that copy without saying so, the session bus knows none of
# its D-Bus services, ~/.local/bin comes first on PATH (as on a system
# without the package, where it is the only appgrid), install.py is told
# to coexist, and the checks read /proc: which binary runs and which
# libraries plasmashell and the daemon mapped.
#
# With FROM=<an older universal tarball> (a release's asset; there is one
# from 1.8.0 on), that one is installed first, under a 1.9 layout
# (upgrade/appletsrc-1.9: 1.8 kept its widgets the same way), and the new
# one over it: the upgrade a universal user makes. 1.8 was built for
# Plasma 6.5 and older (libPlasma.so.7) and its install.py refuses a newer
# one, rightly: there it was installed before Plasma was updated, and the
# update broke it. That is what a 1.8 user brings to 2.0, and the run makes
# it so - the older install.py skips that check alone. Checked so far:
# 1.8.0, 1.8.5 and 1.9.8.
#
# Usage: [FROM=<older tarball>] scripts/qa/universal.sh <universal tarball> [out dir]
#   Build one: cmake --preset universal && cmake --build build-universal &&
#   packaging/universal/build-package.sh <version> x86_64 build-universal <dir>
# Needs kwin_wayland, plasmashell, kactivitymanagerd, qdbus6 and python3.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
if [ "${1:-}" != --inside ]; then
    tarball=$(realpath "${1:?usage: universal.sh <universal tarball> [out dir]}")
    out=$(realpath -m "${2:-$(mktemp -d --suffix=-appgrid-universal)}")
    # Only an empty folder or an earlier run's (its run.log) is cleared: a
    # mistyped path is not emptied (review 2026-12-27, R2-MIS).
    if [ -n "$(ls -A "$out" 2>/dev/null)" ] && [ ! -e "$out/run.log" ]; then
        echo "not an earlier run's folder, left alone: $out" >&2
        exit 1
    fi
    rm -rf "$out"; mkdir -p "$out"
    home=$(mktemp -d); mark=$(basename "$home")
    cleanup() {
        for dir in /proc/[0-9]*; do
            if { tr '\0' '\n' < "$dir/environ"; } 2>/dev/null | grep -qx "UNIVERSAL_MARK=$mark"; then kill "${dir#/proc/}" 2>/dev/null || true; fi
        done
        rm -rf "$home"
    }
    trap cleanup EXIT
    mkdir -p "$home"/.config "$home"/.cache "$home"/.local/share "$home"/.local/state "$home/pkg"; mkdir -m 700 "$home/run"
    cp "$HOME/.config/kdeglobals" "$home/.config/" 2>/dev/null || true
    if [ -n "${FROM:-}" ]; then
        mkdir -p "$home/pkg-old"
        tar xzf "$(realpath "$FROM")" -C "$home/pkg-old"
        sed -i 's/^\( *missing_libs = \)unresolved_dependencies()$/\1[]  # universal.sh: installed on an older Plasma/' "$home"/pkg-old/*/install.py
        cp "$here/upgrade/appletsrc-1.9" "$home/.config/plasma-org.kde.plasma.desktop-appletsrc"
    else
        cp "$here/universal/appletsrc" "$home/.config/plasma-org.kde.plasma.desktop-appletsrc"
    fi
    tar xzf "$tarball" -C "$home/pkg"
    # Every D-Bus service the system has, but AppGrid's.
    mkdir -p "$home/services"
    for service in /usr/share/dbus-1/services/*.service; do
        case "$(basename "$service")" in dev.xarbit.appgrid*) ;; *) ln -s "$service" "$home/services/" ;; esac
    done
    cat > "$home/bus.conf" <<CONF
<!DOCTYPE busconfig PUBLIC "-//freedesktop//DTD D-Bus Bus Configuration 1.0//EN" "http://www.freedesktop.org/standards/dbus/1.0/busconfig.dtd">
<busconfig>
  <type>session</type>
  <listen>unix:tmpdir=$home/run</listen>
  <auth>EXTERNAL</auth>
  <servicedir>$home/services</servicedir>
  <servicedir>$home/.local/share/dbus-1/services</servicedir>
  <policy context="default"><allow send_destination="*" eavesdrop="true"/><allow eavesdrop="true"/><allow own="*"/></policy>
</busconfig>
CONF
    env -u WAYLAND_DISPLAY -u DISPLAY -u DBUS_SESSION_BUS_ADDRESS -u LC_ALL \
        HOME="$home" XDG_CONFIG_HOME="$home/.config" XDG_CACHE_HOME="$home/.cache" XDG_DATA_HOME="$home/.local/share" \
        XDG_STATE_HOME="$home/.local/state" XDG_RUNTIME_DIR="$home/run" XDG_CURRENT_DESKTOP=KDE KDE_FULL_SESSION=true KDE_SESSION_VERSION=6 \
        DBUS_SYSTEM_BUS_ADDRESS=unix:path=/nonexistent/bus QT_FORCE_STDERR_LOGGING=1 LANG=C.UTF-8 UNIVERSAL_MARK="$mark" \
        UNIVERSAL_OUT="$out" UNIVERSAL_FROM="${FROM:+1}" timeout 180 dbus-run-session --config-file="$home/bus.conf" -- bash "$0" --inside > "$out/run.log" 2>&1 || echo "run failed: $out/run.log"
    cp -r "$home/.config" "$out/config-after" 2>/dev/null || true
    find "$home/.local" "$home/.config" -path '*appgrid*' -o -name '*appgrid*' 2>/dev/null | sed "s|$home|~|" | sort > "$out/left-after-uninstall" || true
    cleanup
    trap - EXIT
    fails=0
    check() { # <what> <command...>
        if "${@:2}" > /dev/null 2>&1; then echo "ok    $1"; else echo "FAIL  $1"; fails=$((fails + 1)); fi
    }
    if [ -n "${FROM:-}" ]; then
        rc=$out/config-after/plasma-org.kde.plasma.desktop-appletsrc
        check "the older install.py installed the older version" grep -q "^install older: done" "$out/steps"
        check "the older applet is gone from ~/.local" bash -c "! grep -q 'plugins/plasma/applets/dev.xarbit.appgrid.so' '$out/files-after-install'"
        check "the old widget id is gone" bash -c "! grep -qx 'plugin=dev.xarbit.appgrid' '$rc'"
        check "a Launcher widget took its place" grep -qx 'plugin=dev.xarbit.appgrid.launcher' "$rc"
        # The universal package's own update script, in its data directory
        # (~/.local/lib/appgrid/data, last on XDG_DATA_DIRS): Plasma ran it.
        # A package's script in /usr/share on this machine may run too; this
        # is the proof the universal one did.
        check "Plasma ran the universal package's update script" grep -q '/.local/lib/appgrid/data/plasma/shells/org.kde.plasma.desktop/contents/updates/dev.xarbit.appgrid-launcher-plugin-id.js' "$out/config-after/plasmashellrc"
        check "the popup widget is still there" grep -qx 'plugin=dev.xarbit.appgrid.panel' "$rc"
        check "the launcher's settings came along" grep -qx 'gridColumns=7' "$out/config-after/appgridrc"
        check "three launcher widgets: two panels and the desktop" test "$(grep -cx 'plugin=dev.xarbit.appgrid.launcher' "$rc")" = 3
        desk=$(awk '/^\[Containments\]\[[0-9]+\]\[Applets\]\[[0-9]+\]$/ { split($0, part, /[][]+/); cont = part[3]; group = part[5] } /^plugin=dev\.xarbit\.appgrid\.launcher$/ && cont == 8 { print group }' "$rc")
        check "the desktop's widget is where it was" grep -q "Applet-$desk:384,288," "$rc"
    fi
    check "install.py installed it" grep -q "^install: done" "$out/steps"
    check "no shell folder of its own in ~/.local (it hid Plasma's desktop)" bash -c "! grep -q 'share/plasma/shells/' '$out/files-after-install'"
    check "plasmashell loaded the desktop shell" bash -c "! grep -q 'Invalid corona package metadata' '$out/plasmashell.log' && test -s '$out/config-after/plasmashellrc'"
    check "plasmashell mapped the Launcher widget from ~/.local" grep -q "/.local/lib/qt6/plugins/plasma/applets/dev.xarbit.appgrid.launcher.so" "$out/plasmashell.maps"
    check "plasmashell mapped the Popup widget from ~/.local" grep -q "/.local/lib/qt6/plugins/plasma/applets/dev.xarbit.appgrid.panel.so" "$out/plasmashell.maps"
    check "plasmashell mapped no AppGrid from /usr" bash -c "! grep -E '^/usr/.*(appgrid|xarbit)' '$out/plasmashell.maps'"
    check "the daemon runs ~/.local/bin/appgrid" grep -q "/.local/bin/appgrid$" "$out/daemon.exe"
    check "the daemon mapped its core from ~/.local" grep -q "/.local/lib/appgrid/libappgridcore.so" "$out/daemon.maps"
    check "the settings run ~/.local/bin/appgrid" grep -q "/.local/bin/appgrid$" "$out/settings.exe"
    # The old id's placeholder fails to load until it is swapped: expected.
    grep -hiE 'appgrid|dev\.xarbit' "$out/plasmashell.log" "$out/daemon.log" 2>/dev/null \
        | grep -v 'error when loading applet "dev.xarbit.appgrid"' > "$out/warnings" || true
    check "no AppGrid warning in plasmashell's or the daemon's log" test ! -s "$out/warnings"
    check "uninstall.py ran" grep -q "^uninstall: done" "$out/steps"
    check "nothing of AppGrid's left in ~/.local after it" bash -c "! grep -E 'appgrid|xarbit' '$out/left-after-uninstall' | grep -vE '^~/.config/(appgridrc|appgridstaterc)$|^~/.local/state/appgridstaterc$'"
    # The verdict as the exit status too, for whatever runs this (review
    # 2026-12-27, R4-MIS).
    if [ "$fails" = 0 ]; then
        echo PASS
        exit 0
    fi
    echo "$fails failed: $out"
    exit 1
fi
out=$UNIVERSAL_OUT
pkg=$(ls -d "$HOME"/pkg/appgrid-universal-*)
step() { echo "$1" >> "$out/steps"; }
kwin_wayland --virtual --width 1920 --height 1080 --no-lockscreen --socket wl-univ > "$out/kwin.log" 2>&1 &
kwin=$!
# Ended by its PID however this script ends: kwin_wayland has cap_sys_nice,
# its environment cannot be read, so the outer run's mark never finds it
# (review 2026-12-27, G1-DS, R1-MIS).
trap 'kill "$kwin" 2>/dev/null || true' EXIT
for _ in $(seq 60); do [ -S "$XDG_RUNTIME_DIR/wl-univ" ] && break; sleep 0.25; done
export WAYLAND_DISPLAY=wl-univ QT_QPA_PLATFORM=wayland
# kactivitymanagerd as the bus starts it, once (see upgrade-from-1.9.sh),
# with the compositor it needs.
dbus-update-activation-environment WAYLAND_DISPLAY QT_QPA_PLATFORM XDG_CURRENT_DESKTOP
for _ in $(seq 40); do qdbus6 org.kde.ActivityManager /ActivityManager/Activities CurrentActivity > /dev/null 2>&1 && break; sleep 0.25; done
# The layout's desktop is the session's activity's.
activity=$(qdbus6 org.kde.ActivityManager /ActivityManager/Activities CurrentActivity 2>/dev/null || true)
sed -i "s|@ACTIVITY@|$activity|" "$HOME/.config/plasma-org.kde.plasma.desktop-appletsrc"

if [ -n "${UNIVERSAL_FROM:-}" ]; then
    old=$(ls -d "$HOME"/pkg-old/appgrid-universal-*)
    ( cd "$old" && python3 install.py --yes --allow-coexist ) > "$out/install-older.log" 2>&1 && step "install older: done" || step "install older: failed"
fi
( cd "$pkg" && python3 install.py --yes --allow-coexist ) > "$out/install.log" 2>&1 && step "install: done" || step "install: failed"
find "$HOME/.local" -type f | sed "s|$HOME|~|" | sort > "$out/files-after-install"
# The session's environment, as a login has it: what the install put in
# plasma-workspace/env, with ~/.local/bin first (see the header).
for script in "$HOME"/.config/plasma-workspace/env/*.sh; do [ -f "$script" ] && . "$script"; done
export PATH="$HOME/.local/bin:$PATH"
dbus-update-activation-environment WAYLAND_DISPLAY QT_QPA_PLATFORM XDG_CURRENT_DESKTOP PATH QT_PLUGIN_PATH XDG_DATA_DIRS 2>/dev/null || true
kbuildsycoca6 > /dev/null 2>&1 || true

plasmashell --no-respawn > "$out/plasmashell.log" 2>&1 &
shell=$!
sleep 25
grep -oE '/[^ ]+\.so[^ ]*' "/proc/$shell/maps" | sort -u > "$out/plasmashell.maps" || true
daemon=$(qdbus6 org.freedesktop.DBus / org.freedesktop.DBus.GetConnectionUnixProcessID dev.xarbit.appgrid 2>/dev/null || true)
if [ -n "$daemon" ]; then
    readlink "/proc/$daemon/exe" > "$out/daemon.exe"
    grep -oE '/[^ ]+\.so[^ ]*' "/proc/$daemon/maps" | sort -u > "$out/daemon.maps"
    cp "/proc/$daemon/fd/2" "$out/daemon.log" 2>/dev/null || true
else
    echo none > "$out/daemon.exe"; : > "$out/daemon.maps"
fi
appgrid --configure > "$out/settings.log" 2>&1 &
settings=$!
sleep 6
readlink "/proc/$settings/exe" > "$out/settings.exe" 2>/dev/null || echo none > "$out/settings.exe"
kill "$settings" 2>/dev/null || true
qdbus6 org.kde.plasmashell /MainApplication quit > /dev/null 2>&1 || kill "$shell"
[ -n "$daemon" ] && kill "$daemon" 2>/dev/null || true
sleep 3
( cd "$pkg" && python3 uninstall.py --yes ) > "$out/uninstall.log" 2>&1 && step "uninstall: done" || step "uninstall: failed"
kill "$kwin" 2>/dev/null || true
wait
