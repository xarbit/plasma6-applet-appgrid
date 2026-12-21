// SPDX-FileCopyrightText: 2026 AppGrid Contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The ranges the settings pages are given (SharedSettings::ranges, from
// main.xml, in the app), for the tests that build a page on its own.
.pragma library
var ranges = {
    gridColumns: { min: 3, max: 10 },
    gridRows: { min: 2, max: 10 },
    headerButtonsMax: { min: 0, max: 20 },
    recentAppsCount: { min: 0, max: 30 },
    verticalOffset: { min: -100, max: 100 }
}
