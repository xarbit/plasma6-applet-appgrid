#!/bin/sh
# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# `appgrid --at-login`, the autostart entry: no daemon where Plasma's layout
# has only a Panel widget, the daemon where it has a Launcher widget
# (LoginStart). Run through run-with-activities.sh (private bus); $1 is the
# appgrid binary.
set -u
bin=$1
config=$(mktemp -d)
trap 'rm -rf "$config"; [ -n "${pid:-}" ] && kill -KILL "$pid" 2>/dev/null' EXIT
export XDG_CONFIG_HOME="$config"
owner() {
    dbus-send --session --print-reply --dest=org.freedesktop.DBus / org.freedesktop.DBus.NameHasOwner string:dev.xarbit.appgrid 2>/dev/null | grep -q "boolean true"
}
layout() {
    printf '[Containments][2]\nplugin=org.kde.panel\n\n[Containments][2][Applets][5]\nplugin=%s\n' "$1" > "$config/plasma-org.kde.plasma.desktop-appletsrc"
}

layout dev.xarbit.appgrid.panel
QT_QPA_PLATFORM=offscreen timeout 10 "$bin" --at-login >/dev/null 2>&1
status=$?
[ "$status" -eq 0 ] || { echo "with a Panel widget only it did not just leave (status $status)"; exit 1; }
owner && { echo "with a Panel widget only a daemon started"; exit 1; }

layout dev.xarbit.appgrid.launcher
# Where AppGrid is installed, the bus activates the daemon (its unit), and
# this process leaves; elsewhere it becomes the daemon. Either way one has the
# name, and that one is stopped after.
QT_QPA_PLATFORM=offscreen "$bin" --at-login >/dev/null 2>&1 &
i=0
while ! owner && [ "$i" -lt 100 ]; do
    sleep 0.1
    i=$((i + 1))
done
owner || { echo "with a Launcher widget no daemon started"; exit 1; }
pid=$(dbus-send --session --print-reply --dest=org.freedesktop.DBus / org.freedesktop.DBus.GetConnectionUnixProcessID string:dev.xarbit.appgrid | sed -n 's/.*uint32 //p')
kill -TERM "$pid"
i=0
while kill -0 "$pid" 2>/dev/null && [ "$i" -lt 80 ]; do
    sleep 0.1
    i=$((i + 1))
done
pid=
echo "the daemon starts at login where a Launcher widget is"
