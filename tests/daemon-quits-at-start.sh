#!/bin/sh
# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# A SIGTERM while the daemon starts up - before its event loop runs - stops
# it: systemd stopping the unit during a slow login waited out its timeout
# (review 2026-12-14 second round, D1-MI). Run through run-with-activities.sh
# (private bus, throwaway home); $1 is the appgrid binary.
set -u
bin=$1
for delay in 0.05 0.2; do
    QT_QPA_PLATFORM=offscreen "$bin" --daemon >/dev/null 2>&1 &
    pid=$!
    sleep "$delay"
    kill -TERM "$pid" 2>/dev/null
    i=0
    while kill -0 "$pid" 2>/dev/null && [ "$i" -lt 80 ]; do
        sleep 0.1
        i=$((i + 1))
    done
    if kill -0 "$pid" 2>/dev/null; then
        echo "SIGTERM after ${delay} s: the daemon is still running 8 s later"
        kill -KILL "$pid"
        exit 1
    fi
done
echo "SIGTERM during start-up stops the daemon"
