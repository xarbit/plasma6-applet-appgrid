# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
# shellcheck shell=bash
# Started, open, hidden; and hidden once more.
sleep 12
probe "snap 1-started"
launcher Toggle
sleep 3
probe "snap 2-open"
hidden
probe "snap 3-hidden"
launcher Toggle
sleep 2
hidden
probe "snap 4-hidden-again"
