# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
# shellcheck shell=bash
# What a grid tile and a search result row hold, and who made it: with
# PRELOAD=alloctrack.so, compare the dumps with live.py.
sleep 12
launcher Toggle
sleep 3
probe census 1
probe "live grid-before.live" 2
probe "drop appGrid" 2
probe "live grid-after.live" 2
launcher Hide
sleep 2
launcher Toggle
sleep 2
probe "text fire" 3
probe "live rows-before.live" 2
probe "drop searchResultsList" 2
probe "live rows-after.live" 2
