/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

.pragma library

// Freedesktop fallback icon, shown when an app exposes no icon name.
var DEFAULT_ICON = "application-x-executable"

// How long a drag must rest over something before it acts on it - a folder
// it would fold into, the drill bar's way back, the Favorites tab - so a
// quick pass-over does nothing (review 2026-12-14, R3-DS (F2): three
// constants, 500, 500 and 600). Not scaled with the animation speed: with
// animations off that would be no pause at all.
var DRAG_DWELL_MS = 500
// The panel popup's first size, in icons per row and rows: main.xml's
// defaults of gridColumns and gridRows. The settings' columns and rows size
// the launcher window; the popup keeps the size it is dragged to (Plasma),
// so they are not offered for it (QA 2026-12-20, Kingproone).
var POPUP_COLUMNS = 5
var POPUP_ROWS = 4

// Dimmed secondary text: the lowest opacity that keeps it readable (WCAG AA on
// the Breeze themes; review 2026-12-14, Z5-DS and second round, F15-DS).
// scripts/check_text_contrast.py holds every label to it.
var SECONDARY_TEXT_OPACITY = 0.7

// Row opacity for a hidden app shown in search results (when "show hidden in
// search" is on): dimmed enough to read as hidden, legible enough to still pick.
var HIDDEN_RESULT_OPACITY = 0.55

// How the apps show (the categoryView setting): one flat grid, a section
// per category, or the categories as folders.
var CategoryView = {
    Flat: 0,
    Titles: 1,
    Folders: 2,
}

// actionsAlignment config values: the actions in a bar of their own.
var Alignment = {
    Left: 0,
    Center: 1,
    Right: 2,
}

// hoverAnimation config values (config/main.xml; the Appearance page's combo
// picks by them). The sort modes are the C++ AppFilterModel.SortMode enum.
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
