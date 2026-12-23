# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
# shellcheck shell=bash
# The grid's place frame by frame (STAYTOP=1 for the probe's trace): the
# first open after the start, one soon after, and one after the hidden
# window's trim.
sleep 12
launcher Toggle
sleep 2
launcher Hide
sleep 3
launcher Toggle
sleep 2
hidden
launcher Toggle
sleep 2
launcher Hide
