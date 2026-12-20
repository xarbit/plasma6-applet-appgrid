/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Pushes the persisted sort settings into the AppFilterModel
    when the panel opens and resets (GridPanel.syncModelFromConfig()). The
    search toggles the controller follows itself (AppGridController::setConfig);
    the recents cap reaches its row directly (GridHost).

    The per-user state is NOT bridged here: the hidden apps live in the
    shared LaunchStateStore (appgridrc), how much and which apps were used
    in KActivities (AppUsage, #242), and the C++ side syncs both into the
    model, so every variant and the daemon share them. See
    src/state/launchstatestore.h and docs/usage.md.

    `cfg` is the ConfigCache read surface. Kept injected so the panel doesn't
    reach globals and this tests with plain stubs.
*/

import QtQuick

QtObject {
    id: root

    property var appsModel: null
    property var cfg: null // read surface (ConfigCache)
    // The sort as there is one (Features.sortMode): Most Used needs the
    // usage history. Applied now when it changes, not only on open.
    property int sortMode: 0
    onSortModeChanged: if (appsModel) appsModel.sortMode = sortMode

    // Push config -> model. The controller feeds the favourites (from its
    // KActivities model) and the launch state (from its LaunchStateStore)
    // into the model itself, not here.
    function sync() {
        if (!appsModel || !cfg)
            return
        appsModel.sortMode = sortMode
        appsModel.sortFavoritesAlphabetically = cfg.sortFavoritesAlphabetically
    }
}
