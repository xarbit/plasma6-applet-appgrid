#!/bin/sh
# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# run-with-activities.sh clears what an interrupted run left behind - a
# process with its mark whose throwaway home is gone - and leaves alone one
# of a run still going (its home is there): the kactivitymanagerd a test
# timing out or a stopped run left kept running, handed to the service
# manager.
#
#   run-with-activities-reaps.sh <run-with-activities.sh>
set -eu
wrapper=$1
work=$(mktemp -d)
trap 'kill "$stale" "$live" 2>/dev/null || true; rm -rf "$work"' EXIT
mkdir "$work/live"
env APPGRID_TEST_PRIVATE_BUS=1 XDG_DATA_HOME="$work/gone" sleep 60 &
stale=$!
env APPGRID_TEST_PRIVATE_BUS=1 XDG_DATA_HOME="$work/live" sleep 60 &
live=$!
# Their environments are readable once they run.
sleep 0.2
sh "$wrapper" true
sleep 0.2
if kill -0 "$stale" 2>/dev/null; then
    echo "FAIL: the leftover of an interrupted run is still running" >&2
    exit 1
fi
if ! kill -0 "$live" 2>/dev/null; then
    echo "FAIL: a running test's process was stopped" >&2
    exit 1
fi
echo PASS
