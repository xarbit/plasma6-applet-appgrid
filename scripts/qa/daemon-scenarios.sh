#!/bin/bash
# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# The daemon through the memory scenarios (scripts/memory: typing, the views,
# searches, a walk and long use, the recents row on), in a KWin and on a bus
# of their own with a copy of your settings and apps; then every warning from
# AppGrid's own QML or C++, counted per scenario. The runners', Akonadi's and
# the scratch session's own messages are left out: they are not AppGrid's.
# The views scenario's "drop" empties the result list's model on purpose,
# so its one warning about that model is the probe's, also left out.
#
# Usage: scripts/qa/daemon-scenarios.sh <appgrid binary> [out dir]
# Takes about 12 minutes.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
bin=$(realpath "$1")
out=$(realpath -m "${2:-$(mktemp -d --suffix=-appgrid-scenarios)}")
mkdir -p "$out"
# Named apart from an appgrid of the session, which a restart would end.
cp "$bin" "$out/ag-measured"
clean=0
for scenario in type views search walk long; do
    CONFIG=showRecentApps=true bash "$here/../memory/measure.sh" "$out/ag-measured" "$scenario" "$out/$scenario" > "$out/$scenario.out" 2>&1
    mine=$(grep -E 'qrc:/qt/qml/appgrid|Binding loop|^appgrid|dev\.xarbit\.appgrid:' "$out/$scenario/daemon.log" \
        | grep -v 'SearchResultsList.qml:[0-9]*:[0-9]*: Unable to assign \[undefined\] to QAbstractItemModel' || true)
    if [ -n "$mine" ]; then
        echo "== $scenario:"
        printf '%s\n' "$mine" | sed -E 's/:[0-9]+:[0-9]+:/:/' | sort | uniq -c
        clean=1
    else
        echo "== $scenario: no warning of AppGrid's"
    fi
done
echo "all of it: $out"
exit "$clean"
