/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

.pragma library

// Plugin id of the panel-icon variant. Config pages use it to gate
// panel-only knobs that the centered variant ignores.
var PLUGIN_ID_PANEL = "dev.xarbit.appgrid.panel"

// Plugin id of the centered popup variant — also the default launcher
// icon name (the .desktop icon AppGrid ships under hicolor).
var PLUGIN_ID_CENTER = "dev.xarbit.appgrid"

// Freedesktop fallback icon, shown when an app exposes no icon name.
var DEFAULT_ICON = "application-x-executable"

// How long a drag must rest over something before it acts on it - a folder
// it would fold into, the drill bar's way back, the Favorites tab - so a
// quick pass-over does nothing (review 2026-12-14, R3-DS (F2): three
// constants, 500, 500 and 600). Not scaled with the animation speed: with
// animations off that would be no pause at all.
var DRAG_DWELL_MS = 500

// Dimmed secondary text: the lowest opacity that keeps it readable (WCAG AA on
// the Breeze themes; review 2026-12-14, Z5-DS and second round, F15-DS).
// scripts/check_text_contrast.py holds every label to it.
var SECONDARY_TEXT_OPACITY = 0.7

// Row opacity for a hidden app shown in search results (when "show hidden in
// search" is on): dimmed enough to read as hidden, legible enough to still pick.
var HIDDEN_RESULT_OPACITY = 0.55

// hoverAnimation config values (config/main.xml; the Appearance page's combo
// picks by them). The sort modes are the C++ AppFilterModel.SortMode enum.
// How the apps show (the categoryView setting): one flat grid, a section
// per category, or the categories as folders.
var CategoryView = {
    Flat: 0,
    Titles: 1,
    Folders: 2,
}

var HoverAnimation = {
    None: 0,
    Shake: 1,
    Grow: 2,
    Bounce: 3,
    Spin: 4,
    Shuffle: 5,
}

// Touch flick tuning for the app grids (#234). Qt's default cap of 2500 px/s
// makes a quick swipe stop early; these are the values Kirigami's
// ScrollablePage sets for the same reason (QTBUG-121500).
var FLICK_MAX_VELOCITY = 5000
var FLICK_DECELERATION = 1500
