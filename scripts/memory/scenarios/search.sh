# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
# shellcheck shell=bash
# With a dozen searches.
sleep 12
launcher Toggle
sleep 3
hidden
probe "snap 1-hidden"
launcher Toggle
sleep 2
for text in i in int inter "" f fi fire "" calc 12*7 set syst konsole ""; do
    probe "text $text" 1.2
done
probe "snap 2-searched"
hidden
probe "snap 3-hidden"
