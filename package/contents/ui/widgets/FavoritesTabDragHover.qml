/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Drag-hover tab switch for the Favorites tab button: when the user
    hovers a drag (own delegate or external .desktop file) over the button
    for ~600 ms, switch to the favorites tab so they can drop onto it.

    Drop in as a child of the tab button:

        PlasmaComponents.ToolButton {
            ...
            FavoritesTabDragHover { target: categoryBar }
        }
*/

import QtQuick

import "../controllers"
import "../js/constants.js" as Const

DropArea {
    id: hover

    // The CategoryBar whose favoritesToggled(true) we call once the
    // dwell timer fires.
    required property var target

    // Dwell time before the tab switches, so a passing cursor doesn't trip it.
    property int dwellMs: Const.DRAG_DWELL_MS

    anchors.fill: parent

    Timer {
        id: dwell
        interval: hover.dwellMs
        onTriggered: {
            if (!hover.target.favoritesActive)
                hover.target.favoritesToggled(true)
        }
    }

    // Own drag of an app that's already a favourite: re-adding it is a no-op, so
    // forbid the drop. Don't dwell-switch, and flag the shared drag source so
    // the #193 remove area stands down too. The drag is kept here, its action
    // none (the forbidden cursor, the drop cancels): refused outright, the area
    // never held it, never heard it leave, and the flag stayed - the favourite
    // could not be dropped out to remove it any more. A multi-drag is judged
    // by all its apps, not by the cell it was grabbed from: blocked only when
    // every one is a favourite already.
    function _blocked(drag) {
        const source = drag.source
        if (!source || !hover.target.isFavorite)
            return false
        const apps = source.draggedStorageIds || []
        return apps.length > 0 && apps.every(id => hover.target.isFavorite(id))
    }

    function _sync(drag) {
        if (_blocked(drag)) {
            dwell.stop()
            drag.source.blockedOnFavoritesTab = true
            drag.source.dropWillRemove = false
            drag.accept(Qt.IgnoreAction)
        } else if (!dwell.running) {
            // Refresh dwell on cursor movement so a stationary hover still fires
            // even if the drag system doesn't re-emit `entered` for sub-pixel moves.
            dwell.restart()
        }
    }

    onEntered: hover._sync(drag)
    onPositionChanged: hover._sync(drag)
    // Refused, it is not taken.
    onDropped: drop => {
        if (hover._blocked(drop))
            drop.accepted = false
    }
    onExited: {
        dwell.stop()
        const source = drag.source as DragSource
        if (source) source.blockedOnFavoritesTab = false
    }
}
