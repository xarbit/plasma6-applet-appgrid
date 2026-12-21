# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
# shellcheck shell=bash
# Fifteen rounds of searching and settings: a day's use, short.
sleep 12
launcher Toggle
sleep 3
hidden
probe "snap 1-hidden"
for part in 2-after-5 3-after-10 4-after-15; do
    for _ in 1 2 3 4 5; do
        launcher Toggle
        sleep 1
        for text in f fi fire "" set syst ""; do
            probe "text $text" 0.7
        done
        launcher Hide
        sleep 1
        launcher Configure
        sleep 3
        probe closesettings 1
    done
    sleep 13
    probe "snap $part"
done
