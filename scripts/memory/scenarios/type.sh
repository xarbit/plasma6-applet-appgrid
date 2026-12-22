# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
# shellcheck shell=bash
# Each key's stall: a few words typed and deleted again, three times.
sleep 12
launcher Toggle
sleep 2
for _ in 1 2 3; do
    for words in "web browser" "internet" "system settings"; do
        probe "type $words" 3.2
    done
done
