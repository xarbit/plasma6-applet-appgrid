#!/bin/sh
# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# `appgrid --replace` takes over from a running daemon: it asks it to quit
# first. It waited a second and forwarded a toggle to the old one instead,
# against its own help text (review 2026-12-15, D3-OP). Run through
# run-with-activities.sh (private bus); $1 is the appgrid binary, $2 the
# test_standaloneclient binary, whose --fake-daemon mode records its calls
# and lets go of the name on Quit.
set -u
appgrid=$1
fake=$2
calls=$(mktemp)
"$fake" --fake-daemon "$calls" >/dev/null 2>&1 &
holder=$!
sleep 0.5
nodata=$(mktemp -d)
XDG_DATA_DIRS=$nodata QT_QPA_PLATFORM=offscreen "$appgrid" --replace --daemon >/dev/null 2>&1 &
replacing=$!
sleep 2
kill "$replacing" "$holder" 2>/dev/null
wait "$replacing" 2>/dev/null
rmdir "$nodata"
if grep -qx "Quit" "$calls"; then
    echo "the running daemon was asked to quit"
    rm -f "$calls"
    exit 0
fi
echo "not asked to quit: $(cat "$calls")"
rm -f "$calls"
exit 1
