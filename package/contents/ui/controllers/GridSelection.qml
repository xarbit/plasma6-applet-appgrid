/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The multi-selection of an app grid with an optional recents row above
    it (the app grid and the category sections). SelectionState works in one
    index space; here the recents take 0 .. recentCount-1 and the grid
    follows, so Shift+Arrow extends a range across the boundary just like
    within either part. The grid-index helpers translate at that boundary,
    and do nothing while the grid has multi-selection off.
*/

import QtQuick

SelectionState {
    id: gridSelection

    // --- Inputs (bound by the grid) ---

    // Whether this grid supports multi-selection right now.
    property bool active: false
    property var appsModel: null
    // GridHost.recentApps: the shown recents, the first recentCount indices.
    property var recentApps: null
    property int recentCount: 0
    // Apps in the grid itself (without the recents).
    property int itemCount: 0
    // The grid's cursor: in the recents row, or in the grid.
    property int recentIndex: -1
    property int currentIndex: -1
    // Callable: the storageId of grid item @p index, "" if it has none.
    property var gridSidAt: function(index) { return "" }
    // The grid's model, to follow its rows changing (optional).
    property var gridModel: null

    // The cursor in the shared index space.
    readonly property int virtualIndex: recentIndex >= 0 ? recentIndex
                                        : currentIndex >= 0 ? recentCount + currentIndex
                                        : -1

    gridCount: recentCount + itemCount

    // The anchor is an index into the recents and the grid, and the recents
    // change under it: the row fills in after the first layout, follows the
    // width, and reorders (a launch, in this launcher or another) at the same
    // count. It stays on its app: kept by storage id and found again when the
    // recents or the grid change, dropped when that app is no longer shown
    // (review 2026-12-13, E4-DS; at the same count, review 2026-12-14,
    // E13-DS; the grid, second round, E1-GLM).
    property string _anchorSid: ""
    property bool _reanchoring: false
    onAnchorChanged: {
        if (!_reanchoring)
            _anchorSid = anchor >= 0 ? sidAt(anchor) : ""
    }
    function _reanchor() {
        if (anchor < 0 || _anchorSid === "" || sidAt(anchor) === _anchorSid)
            return
        let found = -1
        // Not gridCount: in onRecentCountChanged its binding may not have
        // caught up with the new count yet.
        const count = recentCount + itemCount
        for (let i = 0; i < count && found < 0; ++i) {
            if (sidAt(i) === _anchorSid)
                found = i
        }
        _reanchoring = true
        anchor = found
        _reanchoring = false
    }
    onRecentCountChanged: _reanchor()
    onItemCountChanged: _reanchor()
    property Connections _gridChange: Connections {
        target: gridSelection.gridModel || null
        ignoreUnknownSignals: true
        function onModelReset() { gridSelection._reanchor() }
        function onLayoutChanged() { gridSelection._reanchor() }
        function onRowsMoved() { gridSelection._reanchor() }
    }
    property Connections _recentsChange: Connections {
        target: gridSelection.recentApps
        ignoreUnknownSignals: true
        // A reorder of the recents is a reset too (AppIdsModel::setIds).
        function onModelReset() { gridSelection._reanchor() }
    }
    sidAt: function(index) {
        if (index < 0)
            return ""
        if (index < recentCount)
            return recentApps ? recentApps.storageIdAt(index) : ""
        return gridSidAt(index - recentCount)
    }

    // --- Grid-index helpers ---

    function toggleSelectionAt(gridIndex) {
        if (active) toggleAt(recentCount + gridIndex)
    }
    // A recent, at its own index (the recents come first).
    function toggleRecentAt(recentIndex) {
        if (active && recentIndex >= 0 && recentIndex < recentCount) toggleAt(recentIndex)
    }
    function toggleSelectionBySid(sid) {
        if (active) toggleSid(sid, -1)
    }
    function rangeSelectTo(gridIndex) {
        if (active) rangeTo(recentCount + gridIndex)
    }
    // Ctrl/Shift+click on a grid cell; true when the click was a selection.
    function applyClickModifiers(mouse, gridIndex) {
        return active ? applyModClick(mouse, recentCount + gridIndex) : false
    }
    // The same for a recents cell, which already sits at its own index.
    function applyRecentClickModifiers(mouse, recentIndex) {
        return active ? applyModClick(mouse, recentIndex) : false
    }
    function selectAllVisible() {
        if (active) selectAll(virtualIndex)
    }
    // Enter on the grid: several selected apps go to @p launchMany(sids) (the
    // bulk launch, with its confirmation), else @p launchCurrent() starts the
    // cursor's entry. The selection stays for the bulk launch, as the
    // context menu's Launch keeps it: its confirmation can be cancelled, and
    // a launch closes the launcher, whose next opening clears it
    // (resetView). Cleared at once, Cancel lost it (review 2026-12-27,
    // E2-DS).
    function activate(launchMany, launchCurrent) {
        const sids = sidList()
        if (sids.length > 1) {
            launchMany(sids)
            return
        }
        launchCurrent()
        clear()
    }
    // What a drag of the selection carries: worked out once per change of
    // the selection, not once per selected cell (review 2026-12-15, F24-SO).
    readonly property var selectedUrls: desktopFileUrls(appsModel)
    readonly property var selectedIcons: iconNames(appsModel)
}
