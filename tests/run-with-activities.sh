#!/bin/sh
# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# Runs a test on a private session bus with a throwaway home for everything
# kactivitymanagerd and KSycoca write: the bus activates its own
# kactivitymanagerd, which inherits these paths, so the user's favourites
# database and session bus are never touched.
set -eu
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
export XDG_DATA_HOME="$d/data" XDG_CONFIG_HOME="$d/config" XDG_CACHE_HOME="$d/cache" XDG_STATE_HOME="$d/state"
export APPGRID_TEST_PRIVATE_BUS=1
# Run by hand too: never on the owner's Wayland session (review 2026-12-15,
# G2-SO).
: "${QT_QPA_PLATFORM:=offscreen}"
export QT_QPA_PLATFORM
mkdir -p "$XDG_DATA_HOME/applications" "$XDG_CONFIG_HOME" "$XDG_CACHE_HOME" "$XDG_STATE_HOME"
# Services the private bus activated (kactivitymanagerd, and with it the
# portal and the secret service) outlive dbus-run-session and keep the test
# output open: stop every process attached to this bus before leaving.
dbus-run-session -- sh -c '
"$@"; rc=$?
for env in /proc/[0-9]*/environ; do
    pid=${env#/proc/}; pid=${pid%/environ}
    [ "$pid" = "$$" ] && continue
    if tr "\0" "\n" < "$env" 2>/dev/null | grep -qxF "DBUS_SESSION_BUS_ADDRESS=$DBUS_SESSION_BUS_ADDRESS"; then
        kill "$pid" 2>/dev/null || true
    fi
done
exit $rc
' sh "$@"
