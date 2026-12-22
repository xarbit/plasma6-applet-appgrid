#!/bin/sh
# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# `appgrid --configure` is the settings window in a process of its own: it
# starts no daemon, and a second launch hands over to it and leaves
# (SettingsProcess). Run through run-with-activities.sh (private bus,
# throwaway home); $1 is the appgrid binary.
set -u
bin=$1
owner() {
    dbus-send --session --print-reply --dest=org.freedesktop.DBus / org.freedesktop.DBus.NameHasOwner "string:$1" 2>/dev/null | grep -q "boolean true"
}
QT_QPA_PLATFORM=offscreen "$bin" --configure >/dev/null 2>&1 &
pid=$!
trap 'kill -KILL "$pid" 2>/dev/null' EXIT
i=0
while ! owner dev.xarbit.appgrid.settings && [ "$i" -lt 100 ]; do
    sleep 0.1
    i=$((i + 1))
done
fail() {
    echo "$1"
    exit 1
}
owner dev.xarbit.appgrid.settings || fail "the settings process never took its name"
owner dev.xarbit.appgrid && fail "the settings started a daemon"
[ "$(cat /proc/$pid/comm)" = appgrid-cfg ] || fail "named $(cat /proc/$pid/comm) in a process list, not appgrid-cfg"
QT_QPA_PLATFORM=offscreen timeout 10 "$bin" --configure --plasmoid-id=42 >/dev/null 2>&1
status=$?
[ "$status" -eq 0 ] || fail "a second launch did not hand over and leave (status $status)"
kill -0 "$pid" 2>/dev/null || fail "the first settings process is gone"
owner dev.xarbit.appgrid && fail "the second launch started a daemon"
kill -TERM "$pid"
wait "$pid" 2>/dev/null
echo "the settings run on their own, one at a time"
