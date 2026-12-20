/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Dragging an app along the category sections, while the menu's
    categories are arranged in AppGrid (docs/menu-editing.md, #241): as the
    grids' FavoritesReorderArea, live - the apps make room where it would
    go, across rows and sections (CategoryRowsModel's drag session) - and
    let go, made in the menu (CategoryEditing.sectionDrop): reordered in its
    group, or moved into another, added with Ctrl (Plasma's copy action);
    one the menu cannot take goes back. Near the top or the bottom the list
    scrolls on (EdgeAutoScroller).

    Only the sections' own single-app drags: a multi-selection, a drag from
    elsewhere or out of the launcher is left as it was. Leaving the list
    puts the app back - a tab may take it (CategoryTabButton).
*/

import QtQuick

import "../controllers"

DropArea {
    id: area

    // The CategoryGridView it serves (var: views imports widgets), and the
    // tabs' edits it makes the drop with (CategoryEditing).
    required property var view
    property var editing: null

    readonly property DragSource _source: view.dragSource
    readonly property var _rows: view.rowsModel

    anchors.fill: parent
    enabled: !!editing && editing.editable && !!_rows

    // One of the sections' own cells, alone: the drag this moves.
    function _isOurs(drag) {
        const source = _source
        return !!source && source.isOwnDrag(drag) && !!source.sourceItem && source.sourceItem.view === view
            && source.sourceStorageId !== "" && source.sourceFolderId === "" && source.sourceStorageIds.length < 2
    }
    function _action(drag) {
        return drag.proposedAction === Qt.CopyAction ? Qt.CopyAction : Qt.MoveAction
    }

    // The row and the cell under @p drag: the app goes there.
    function _follow(drag) {
        const at = mapToItem(view.contentItem, drag.x, drag.y)
        const row = view.indexAt(at.x, at.y)
        const item = row >= 0 ? view.itemAtIndex(row) : null
        if (!item)
            return
        const inRow = item.mapFromItem(view.contentItem, at.x, at.y)
        _rows.dragTo(row, Math.floor(inRow.x / view.cellWidth))
    }

    onEntered: drag => {
        if (!_isOurs(drag)) {
            drag.accepted = false
            return
        }
        if (!_rows.dragging)
            _rows.beginDrag(_source.sourceItem.cellIndex)
        drag.accept(_action(drag))
    }
    onPositionChanged: drag => {
        if (!_rows.dragging)
            return
        // A real scroll holds it off: the rows move under a still pointer.
        if (!(view.moving || edgeScroller.active))
            _follow(drag)
        drag.accept(_action(drag))
    }
    onExited: {
        if (_rows && _rows.dragging)
            _rows.cancelDrag()
    }
    onDropped: drop => {
        if (!_rows.dragging) {
            drop.accepted = false
            return
        }
        const copy = drop.proposedAction === Qt.CopyAction
        if (editing.sectionDrop(_rows.dragResult(), copy)) {
            _rows.commitDrag()
            drop.accept(_action(drop))
        } else {
            _rows.cancelDrag()
            drop.accepted = false
        }
    }

    // Gone or turned off mid-drag (the arrangement changed, the menu no
    // longer arranged here): put back, or the sections would wait for the
    // drag's end for good (review 2026-12-20, K11).
    function _cancel() {
        if (_rows && _rows.dragging)
            _rows.cancelDrag()
    }
    onEnabledChanged: if (!enabled) _cancel()
    Component.onDestruction: _cancel()

    // A drag that ends elsewhere, or is called off: put back.
    Connections {
        target: area._source
        function onIsDragInFlightChanged() {
            if (!area._source.isDragInFlight && area._rows && area._rows.dragging)
                area._rows.cancelDrag()
        }
    }

    EdgeAutoScroller {
        id: edgeScroller
        flickable: area.view
        dropArea: area
    }
}
