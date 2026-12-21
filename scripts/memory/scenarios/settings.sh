# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
# shellcheck shell=bash
# The settings opened and closed five times: what each time leaves behind.
sleep 12
launcher Toggle
sleep 3
hidden
probe "snap 1-hidden"
for round in 1 2 3 4 5; do
    launcher Configure
    sleep 5
    if [ "$round" = 1 ]; then
        probe "snap 2-settings-open"
    fi
    probe closesettings 13
    probe "snap 3-closed-$round"
done
