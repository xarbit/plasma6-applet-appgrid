/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

.pragma library

// Stable KAStats client id for favorites — survives plasmoid remove/re-add
// (Plasmoid.id changes each time), shared across both variants (#147).
var FAVORITES_CLIENT_ID = "dev.xarbit.appgrid.favorites"

// Plugin id of the panel-icon variant. Config pages use it to gate
// panel-only knobs that the centered variant ignores.
var PLUGIN_ID_PANEL = "dev.xarbit.appgrid.panel"

// Plugin id of the centered popup variant — also the default launcher
// icon name (the .desktop icon AppGrid ships under hicolor).
var PLUGIN_ID_CENTER = "dev.xarbit.appgrid"

// Freedesktop fallback icon, shown when an app exposes no icon name.
var DEFAULT_ICON = "application-x-executable"

// Row opacity for a hidden app shown in search results (when "show hidden in
// search" is on): dimmed enough to read as hidden, legible enough to still pick.
var HIDDEN_RESULT_OPACITY = 0.55

// Alpha of the black scrim drawn behind the centered launcher when the
// "dim screen behind launcher" option is on (#170). The window is a
// fullscreen layer-shell surface, so the scrim covers everything under it.
var DIM_OVERLAY_OPACITY = 0.35

// How long the centered window keeps keyboard focus after launching an app,
// invisible, waiting for the launched app to take focus over (see
// GridWindow.closeGridAfterLaunch). Long enough for a running app to raise
// itself or a light app to map its first window; after that the window
// unmaps anyway.
var LAUNCH_FOCUS_HOLD_MS = 1000

// Touch flick tuning for the app grids (#234). Qt's default cap of 2500 px/s
// makes a quick swipe stop early; these are the values Kirigami's
// ScrollablePage sets for the same reason (QTBUG-121500).
var FLICK_MAX_VELOCITY = 5000
var FLICK_DECELERATION = 1500
