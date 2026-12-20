#!/bin/sh
# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# Runs a test on a private session bus with a throwaway home for everything
# kactivitymanagerd and KSycoca write: the bus activates its own
# kactivitymanagerd, which inherits these paths, so the user's favourites
# database and session bus are never touched.
set -eu
# Processes a run before this one left behind: one stopped mid-way (a test
# timing out, a run interrupted) never reaches the clean-up below, and the
# kactivitymanagerd its bus activated lives on, handed to the service
# manager. Theirs carry this script's mark and a throwaway home that is gone
# by now; a run still going (ctest -j) has its home, and stays.
for env in /proc/[0-9]*/environ; do
    # Not ours, or gone meanwhile: unreadable (2> before <, or the shell
    # reports it).
    vars=$(tr "\0" "\n" 2>/dev/null < "$env") || continue
    printf '%s\n' "$vars" | grep -qxF "APPGRID_TEST_PRIVATE_BUS=1" || continue
    home=$(printf '%s\n' "$vars" | sed -n 's/^XDG_DATA_HOME=//p')
    [ -n "$home" ] && [ ! -e "$home" ] || continue
    pid=${env#/proc/}; pid=${pid%/environ}
    kill "$pid" 2>/dev/null || true
done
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
    if tr "\0" "\n" 2>/dev/null < "$env" | grep -qxF "DBUS_SESSION_BUS_ADDRESS=$DBUS_SESSION_BUS_ADDRESS"; then
        kill "$pid" 2>/dev/null || true
    fi
done
exit $rc
' sh "$@"
