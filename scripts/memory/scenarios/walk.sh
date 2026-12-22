# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
# shellcheck shell=bash
# The heaps walked after eight rounds of searching and settings, once the
# runners are gone: for heapwalk.py. With PRELOAD=alloctrack.so, by caller.
sleep 14
launcher Toggle
sleep 4
hidden
probe "snap 1-hidden"
probe "walk 1-hidden.walk" 3
for _ in 1 2 3 4 5 6 7 8; do
    launcher Toggle
    sleep 1
    for text in f fi fire "" set syst ""; do
        probe "text $text" 0.8
    done
    launcher Hide
    sleep 1
    launcher Configure
    sleep 4
    probe closesettings 1
done
sleep 75
probe "snap 2-used"
probe "walk 2-used.walk" 3
