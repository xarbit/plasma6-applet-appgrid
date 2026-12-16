/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The "Shuffle" hover animation, one for every grid of the panel (QA
    2026-12-15, QA13): hovering an app icon swaps it with a random other app
    icon shown in the same scrolling view - the flat grid, the favourites and
    their folders, the menu folders, the category sections, the recents row.
    The swap is visual only (the apps stay where they are). With an overlay
    the two icons fly to each other's place first; without one they swap at
    once.

    It knows the cells, not the grids: an app cell registers here (its
    CellStyle's shuffle) and shows the icon this puts in its displayIcon. A
    cell given another app - a reused delegate, a changed row - drops its
    swapped icon itself, so no grid's model is watched.
*/

import QtQuick

QtObject {
    id: shuffle

    // The ShuffleOverlay the icons fly across: over the whole panel. var,
    // not the type: widgets imports controllers, so naming it here would
    // make the imports circular.
    property var overlay: null

    // The app cells there are (AppIconDelegate): displayIcon, appIcon.
    // Changed in place: nothing binds to the list, it is read when a
    // Shuffle starts (review 2026-12-15, E4-SO: a copy per cell made
    // building a grid quadratic).
    property var _cells: []

    function register(cell) {
        if (_cells.indexOf(cell) < 0)
            _cells.push(cell)
    }
    function unregister(cell) {
        const at = _cells.indexOf(cell)
        if (at >= 0)
            _cells.splice(at, 1)
    }

    // The icon @p cell shows now.
    function _iconOf(cell) {
        return cell.displayIcon || cell.appIcon
    }

    // The view @p item scrolls in: its nearest Flickable, or the top item.
    function _scopeOf(item) {
        let scope = item.parent
        while (scope && scope.parent && scope.contentY === undefined)
            scope = scope.parent
        return scope
    }

    // Whether @p cell shows in @p scope, not scrolled out of it or hidden.
    function _shownIn(cell, scope) {
        if (!cell.visible || _scopeOf(cell) !== scope)
            return false
        const at = cell.mapToItem(scope, cell.width / 2, cell.height / 2)
        return at.x >= 0 && at.y >= 0 && at.x < scope.width && at.y < scope.height
    }

    // The app cells @p cell can swap with: the others shown in its view.
    function candidatesFor(cell) {
        const scope = _scopeOf(cell)
        return _cells.filter(other => other !== cell && _shownIn(other, scope))
    }

    // Swap the icon of @p cell with a random other one in its view.
    function shuffle(cell) {
        const candidates = candidatesFor(cell)
        if (candidates.length === 0)
            return
        const other = candidates[Math.floor(Math.random() * candidates.length)]
        const fromIcon = _iconOf(cell)
        const otherIcon = _iconOf(other)
        if (!overlay) {
            apply(cell, other, fromIcon, otherIcon)
            return
        }
        const fromPos = cell.mapToItem(overlay, cell.iconRect.x, cell.iconRect.y)
        const otherPos = other.mapToItem(overlay, other.iconRect.x, other.iconRect.y)
        overlay.startAnim(fromPos.x, fromPos.y, otherPos.x, otherPos.y, fromIcon, otherIcon, cell, other)
    }

    // Show @p otherIcon on @p cell and @p fromIcon on @p other - both still
    // there: one may have gone with its view during the flight.
    function apply(cell, other, fromIcon, otherIcon) {
        if (_cells.indexOf(cell) < 0 || _cells.indexOf(other) < 0)
            return
        cell.displayIcon = otherIcon
        other.displayIcon = fromIcon
    }

    // Every cell its own icon again.
    function clear() {
        for (const cell of _cells)
            cell.displayIcon = ""
    }

    // The overlay's flight landed: swap the icons for real.
    property Connections _overlayConnection: Connections {
        target: shuffle.overlay
        ignoreUnknownSignals: true
        function onSwapFinished(fromCell, toCell, fromIcon, toIcon) {
            shuffle.apply(fromCell, toCell, fromIcon, toIcon)
        }
    }
}
