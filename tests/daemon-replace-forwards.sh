#!/bin/sh
# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# `appgrid --replace --configure` against a daemon that does not let go of
# its name: after the wait, the request it forwards is the settings, not a
# toggle (review 2026-12-14 second round, D3-DS). Run through
# run-with-activities.sh (private bus); $1 is the appgrid binary, $2 the
# test_standaloneclient binary, whose --fake-daemon mode records its calls.
set -u
appgrid=$1
fake=$2
calls=$(mktemp)
"$fake" --fake-daemon "$calls" --ignore-quit >/dev/null 2>&1 &
holder=$!
sleep 0.5
# No installed AppGrid in its data dirs: the forward holds the daemon to
# the installed build, and an AppGrid installed on the machine would make
# the fake (this build) stale.
nodata=$(mktemp -d)
XDG_DATA_DIRS=$nodata QT_QPA_PLATFORM=offscreen "$appgrid" --replace --configure --plasmoid-id=7 >/dev/null 2>&1
rmdir "$nodata"
sleep 0.3
kill "$holder" 2>/dev/null
if grep -q "ConfigureFor 7" "$calls"; then
    echo "the settings were forwarded"
    rm -f "$calls"
    exit 0
fi
echo "forwarded instead: $(cat "$calls")"
rm -f "$calls"
exit 1
