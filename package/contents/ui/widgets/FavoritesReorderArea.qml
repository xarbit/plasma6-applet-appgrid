/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Drop handler for the favorites grid. Sits behind the delegates (z
    below them so clicks still reach icons) and handles three drag flavours:

      * Reorder (own drag, source is already a favorite, grouped grid): a drag
        session on the grouped model - the rows follow the cursor on a copy of
        the layout, a drop commits it once, leaving the grid cancels it.
        Alphabetically sorted favourites have no order to change.
      * Add-from-other-tab (own drag, source is *not* yet a favorite): the
        user dragged an icon out of All / a category / recents. The session
        shows it at the cursor; only the drop favourites it (KActivities) and
        keeps it there. We never auto-switch tabs during a drag - the user
        must hover the favorites tab button to switch intentionally first
        (see drag-hover handling in CategoryBar).
      * External (file drag from Dolphin / elsewhere): a .desktop becomes an
        app favourite; any other file (an image, a document) becomes a
        file favourite, opened with its default app.
*/

import QtQuick
import dev.xarbit.appgrid.models

import "../controllers"
import "../js/favoriteid.js" as FavoriteId

DropArea {
    id: reorderArea

    // The owning GridView. We read its dragSource, sharedFavoritesModel,
    // favoritesActive flag, findFavoriteRow() helper, plus the standard
    // GridView geometry/animation properties.
    // The AppGridView it serves. var, not the type: views imports widgets,
    // so naming AppGridView here would make the imports circular.
    required property var grid

    // EdgeAutoScroller instance scrolling the same grid; we defer reorder
    // ticks while it's running so the displaced delegates aren't disturbed.
    required property EdgeAutoScroller edgeScroller

    anchors.fill: parent
    z: -1
    // Always alive when the model is available so external file drags can
    // ferry us to the favorites tab. Internal reorder is gated further down
    // on favoritesActive + non-alphabetical mode.
    enabled: grid.sharedFavoritesModel !== null

    // Flat (alphabetical) grid only: an app dragged in from another view is
    // favourited at once and taken back out if the drag leaves. The grouped
    // grid uses the model's drag session instead.
    property bool addPreviewActive: false

    readonly property DragSource _source: grid.dragSource

    // The grid is bound to the grouped (folders) model. Its order is the folder
    // layout, not KAStats order, so reorder goes through the grouped model
    // (issue #18).
    readonly property bool _grouped: grid.favoritesGroupedModel
                                     && grid.model === grid.favoritesGroupedModel

    // Drag-create (issue #18): while a single app favourite hovers the inner area
    // of another cell, a "fold" arms — dropping then creates a folder (onto an
    // app) or adds to it (onto a folder); the thin outer edges reorder instead.
    // Only an app source folds; a folder source reorders only.
    property int _foldCandidate: -1
    // Spring-loaded fold: the cursor must dwell this long over a target's icon
    // before the fold arms, so a quick pass-over keeps reordering and only a
    // deliberate pause merges (Dolphin/Kickoff spring-loaded folders).
    readonly property int foldDwellMs: 500
    // Both single and multi drags can fold onto an icon; a folder source can't,
    // and folding is off while drilled inside a folder (folders are single level,
    // no nesting — #18).
    readonly property bool _canFold: _grouped && _sourceId.length > 0
                                     && _source.sourceFolderId.length === 0
                                     && !grid.favoritesGroupedModel.canGoBack

    // Classify the cursor @p pos (contentItem coords) over target cell @p targetIdx,
    // given the dragged source cell @p sourceIdx (#200):
    //   0 none   — approaching the target's icon, do nothing (keeps the icon
    //              reachable; without this, entering the cell edge swaps first and
    //              the icon slides away before you reach it)
    //   1 fold   — over the icon (or anywhere on a folder cell) → merge
    //   2 reorder — moved past the icon along the travel direction → swap live
    function _dragZone(pos, targetIdx, sourceIdx) {
        const t = grid.itemAtIndex(targetIdx) as AppGridCell
        if (!t)
            return 0
        const fr = t.foldRect
        const fx = t.x + fr.x
        const fy = t.y + fr.y
        if (pos.x >= fx && pos.x <= fx + fr.width && pos.y >= fy && pos.y <= fy + fr.height)
            return 1
        if (sourceIdx < 0)
            return 0
        // Direction of travel, source → target, taken from the grid indices, not
        // the source delegate's pixel centre: itemAtIndex(sourceIdx) can be null
        // right after open (or once the source recycles mid-drag), and the old
        // horizontal fallback then misread a vertical approach as a reorder —
        // swapping instead of folding on the first drag (#200).
        const cols = grid.effectiveColumns || 1
        let dx = (targetIdx % cols) - (sourceIdx % cols)
        let dy = Math.floor(targetIdx / cols) - Math.floor(sourceIdx / cols)
        const len = Math.hypot(dx, dy) || 1
        dx /= len
        dy /= len
        // Cursor offset from the icon centre projected onto the travel direction:
        // past it (the far side) reorders, before it stays neutral.
        const proj = (pos.x - (fx + fr.width / 2)) * dx + (pos.y - (fy + fr.height / 2)) * dy
        return proj > 0 ? 2 : 0
    }

    // Arm the fold highlight for the candidate row (or clear it when @p index < 0).
    function _armFold(index) {
        const gm = grid.favoritesGroupedModel
        if (!_source || index < 0 || !gm) {
            if (_source) {
                _source.foldTargetStorageId = ""
                _source.foldTargetFolderId = ""
            }
            return
        }
        // 1 === AbstractGroupedModel.Folder
        if (gm.entryTypeAt(index) === AbstractGroupedModel.Folder) {
            _source.foldTargetFolderId = gm.folderIdAt(index)
            _source.foldTargetStorageId = ""
        } else {
            _source.foldTargetStorageId = FavoriteId.stripPrefix(gm.favoriteIdAt(index))
            _source.foldTargetFolderId = ""
        }
    }

    function _clearFold() {
        foldDwellTimer.stop()
        _foldCandidate = -1
        _armFold(-1)
    }

    // Arms the fold once the cursor has dwelled foldDwellMs over _foldCandidate.
    Timer {
        id: foldDwellTimer
        interval: reorderArea.foldDwellMs
        onTriggered: reorderArea._armFold(reorderArea._foldCandidate)
    }

    // The bare storage id of the active drag's source, cached on DragSource
    // so it survives delegate recycling when the tab switches mid-drag.
    readonly property string _sourceId: _source ? _source.sourceStorageId : ""

    // True when the active own-drag's source is NOT already a favorite —
    // i.e. the user dragged from All / a category / recents and we should
    // treat the drop as "add to favorites" rather than "reorder".
    function _isAddFromOtherTab(drag) {
        if (!_source || !_source.isOwnDrag(drag) || !_sourceId)
            return false
        return grid.findFavoriteRow(_sourceId) < 0
    }

    // Multi-drag (selection of 2+ favorites) is treated as drag-OUT only.
    // Internal reorder of N items has ambiguous semantics (non-contiguous
    // selection, where do the gaps land?) and most file managers behave the
    // same way: multi-select drag-within stays put, drag-out moves all.
    readonly property bool _isMultiDrag: _source && _source.sourceStorageIds
                                         && _source.sourceStorageIds.length > 1

    // Favourite each dropped external URL: a .desktop becomes an app favourite
    // (by storage id), any other local file an image/document favourite (by URL,
    // opened with its default app). @p insertAt >= 0 places them from that row,
    // -1 appends. Returns the count added.
    function _addExternalUrls(drag, insertAt) {
        if (!drag.hasUrls || !grid.favoritesActive)
            return 0
        let added = 0
        for (const url of drag.urls) {
            const s = url.toString()
            let id = ""
            if (s.endsWith(".desktop")) {
                // The storage id comes from the path (a subdirectory is part
                // of it); a .desktop file outside the applications
                // directories is not an installed app and is skipped rather
                // than stored under a base name nothing resolves.
                const sid = FavoriteId.storageIdFromDesktopUrl(s)
                if (!sid)
                    continue
                id = FavoriteId.toPrefixed(sid)
            } else if (s.startsWith("file://")) {
                id = s
            } else {
                continue
            }
            if (insertAt >= 0) {
                grid.sharedFavoritesModel.addFavorite(id, insertAt)
                insertAt++
            } else {
                grid.sharedFavoritesModel.addFavorite(id)
            }
            added++
        }
        return added
    }

    // The grid cell index under the drag cursor (drag coords → content coords →
    // GridView cell). Used wherever a drop position is needed; the grouped path
    // keeps its own mapToItem because it also needs the point for _dragZone.
    function _dragPosToIndex(drag) {
        const p = mapToItem(grid.contentItem, drag.x, drag.y)
        return grid.indexAt(p.x, p.y)
    }

    onEntered: drag => {
        addPreviewActive = false
        // No tab auto-switch: an unsolicited tab flip during a drag is
        // jarring. The user reaches the favorites tab by hovering its tab
        // button (CategoryBar handles drag-hover switch).
    }

    // Leaving without a drop: the session's rows return to the layout as it
    // was (nothing was saved); the flat grid takes its preview favourite out.
    onExited: {
        if (grid.favoritesGroupedModel)
            grid.favoritesGroupedModel.cancelDrag()
        if (addPreviewActive && _sourceId && grid.sharedFavoritesModel)
            grid.sharedFavoritesModel.removeFavorite(FavoriteId.toPrefixed(_sourceId))
        addPreviewActive = false
        _clearFold()
    }
    // The grid goes mid-drag (the launcher closes): the rows go back too.
    Component.onDestruction: if (grid.favoritesGroupedModel) grid.favoritesGroupedModel.cancelDrag()

    // Open the model's drag session for this drag, once: an app or folder of
    // this grid, or an app dragged in from elsewhere (shown at @p row).
    function _beginSession(drag, row) {
        const gm = grid.favoritesGroupedModel
        if (gm.dragging)
            return true
        if (_isAddFromOtherTab(drag))
            return grid.favoritesActive && gm.beginDragNew(_sourceId, row)
        const from = _source.sourceFolderId.length > 0
            ? gm.indexOfFolder(_source.sourceFolderId)
            : gm.indexOfApp(FavoriteId.toPrefixed(_sourceId))
        return from >= 0 && gm.beginDrag(from)
    }

    onPositionChanged: drag => {
        if (!_source || !_source.isOwnDrag(drag) || !grid.sharedFavoritesModel)
            return
        // Grouped grid: hovering a target's icon arms a fold (single or multi);
        // anywhere else swaps live (single drag). A non-favourite
        // (add-from-other-tab) is added on drop instead.
        if (_grouped) {
            const gm = grid.favoritesGroupedModel
            const gpos = mapToItem(grid.contentItem, drag.x, drag.y)
            const gtarget = grid.indexAt(gpos.x, gpos.y)
            const act = _isAddFromOtherTab(drag) ? Qt.CopyAction : Qt.MoveAction
            // A multi-drag only folds (onto an icon); it never reorders - the
            // gaps for an N-item move are ambiguous - so it has no session.
            const gsource = _isMultiDrag ? -1 : (_beginSession(drag, gtarget) ? gm.dragRow() : -1)
            if (gtarget < 0 || (gtarget === gsource && gsource >= 0)) {
                _clearFold()
                drag.accept(act)
                return
            }
            const zone = _canFold ? _dragZone(gpos, gtarget, gsource) : 2
            if (zone === 1) {
                // Over the target's icon -> start the dwell; the fold arms only if
                // the cursor lingers (foldDwellTimer), so a quick pass-over still
                // reorders. No reflow while dwelling.
                if (_foldCandidate !== gtarget) {
                    _foldCandidate = gtarget
                    _armFold(-1)
                    foldDwellTimer.restart()
                }
                drag.accept(act)
                return
            }
            _clearFold()
            if (zone === 2 && gsource >= 0) {
                // Past the icon -> reflow live. dragTo jumps straight to the
                // target however far the cursor travelled, and the displaced
                // transition animates the catch-up. Only a real scroll (flick /
                // edge auto-scroll) holds it off.
                if (!(grid.flicking || grid.moving || edgeScroller.active))
                    gm.dragTo(gtarget)
            }
            // zone 0 (approaching the icon) -> neutral, keep the icon reachable.
            drag.accept(act)
            return
        }
        // Flat grid: favourites sorted alphabetically (the grouped grid holds
        // the stored order otherwise). The sort places a favourite, so there is
        // nothing to reorder; a single app dragged in from another view is
        // favourited at once (and taken back out if the drag leaves).
        if (!_isMultiDrag && _isAddFromOtherTab(drag) && grid.favoritesActive) {
            if (!addPreviewActive) {
                grid.sharedFavoritesModel.addFavorite(FavoriteId.toPrefixed(_sourceId))
                addPreviewActive = true
            }
            drag.accept(Qt.CopyAction)
        }
    }

    // Grouped grid drop: fold onto an armed target, else commit the session
    // (the reorder or the new app at the cursor); an app the user dragged in is
    // favourited only now.
    function _handleGroupedDrop(drag) {
        const gm = grid.favoritesGroupedModel
        if (!gm)
            return
        const isNew = _isAddFromOtherTab(drag)
        // Armed fold -> add the dragged favourite(s) to the target folder, or make
        // a new folder from the target app + the dragged one(s). Single or multi.
        if (_canFold && (_source.foldTargetFolderId.length > 0 || _source.foldTargetStorageId.length > 0)) {
            const dragged = _isMultiDrag ? _source.sourceStorageIds : [_sourceId]
            const folderId = _source.foldTargetFolderId
            const targetSid = _source.foldTargetStorageId
            gm.cancelDrag()
            for (let i = 0; i < dragged.length; ++i) {
                if (!grid.sharedFavoritesModel.isFavorite(FavoriteId.toPrefixed(dragged[i])))
                    grid.sharedFavoritesModel.addFavorite(FavoriteId.toPrefixed(dragged[i]))
            }
            if (folderId.length > 0) {
                for (let i = 0; i < dragged.length; ++i)
                    gm.addToFolder(folderId, dragged[i])
            } else {
                gm.createFolderFromMembers([targetSid].concat(dragged),
                                           i18nd("dev.xarbit.appgrid", "New Folder"))
            }
            _clearFold()
            drag.accept(Qt.MoveAction)
            return
        }
        _clearFold()
        if (gm.dragging) {
            gm.commitDrag()
            if (isNew)
                grid.sharedFavoritesModel.addFavorite(FavoriteId.toPrefixed(_sourceId))
            drag.accept(isNew ? Qt.CopyAction : Qt.MoveAction)
            return
        }
        // No session (a multi-drag, or dropped before it moved here): favourite
        // what isn't yet; new ones show after the arrangement.
        if (_source && _source.isOwnDrag(drag) && grid.favoritesActive) {
            const sids = _isMultiDrag ? _source.sourceStorageIds : [_sourceId]
            for (let i = 0; i < sids.length; ++i) {
                const prefixed = FavoriteId.toPrefixed(sids[i])
                if (sids[i] && !grid.sharedFavoritesModel.isFavorite(prefixed))
                    grid.sharedFavoritesModel.addFavorite(prefixed)
            }
            drag.accept(Qt.CopyAction)
            return
        }
        if (_addExternalUrls(drag, -1) > 0)
            drag.accept(Qt.CopyAction)
    }

    onDropped: drag => {
        // Stop the dwell now so it can't fire after the drop and arm a stale fold;
        // any fold already armed stays set for the drop handlers below.
        foldDwellTimer.stop()
        if (!grid.sharedFavoritesModel) return
        if (_grouped) {
            _handleGroupedDrop(drag)
            return
        }

        // Add-from-other-tab: the live preview is already in the model at
        // the cursor position. Just commit by clearing the preview flag so
        // onExited won't roll it back. Falls through (returns) early.
        if (addPreviewActive) {
            addPreviewActive = false
            drag.accept(Qt.CopyAction)
            return
        }

        // Multi-drag own-drag → favourite any sids that aren't yet (the sort
        // places them). Sids that are already favorites are skipped
        // (idempotent), which covers a drag within the favourites too.
        if (_isMultiDrag && _source && _source.isOwnDrag(drag)
                && grid.favoritesActive) {
            const sids = _source.sourceStorageIds
            for (let i = 0; i < sids.length; ++i) {
                const prefixed = FavoriteId.toPrefixed(sids[i])
                if (!grid.sharedFavoritesModel.isFavorite(prefixed))
                    grid.sharedFavoritesModel.addFavorite(prefixed)
            }
            drag.accept(Qt.CopyAction)
            return
        }

        // Any other own drag: nothing to reorder in a sorted grid.
        if (_source && _source.isOwnDrag(drag))
            return

        // External file drag (from Dolphin etc.) — add as favourite, but only
        // when the favorites tab is active; a file silently appearing in
        // Favorites from another tab is confusing.
        if (_addExternalUrls(drag, _dragPosToIndex(drag)) > 0)
            drag.accept(Qt.CopyAction)
    }
}
