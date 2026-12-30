/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Drop handler for a grouped grid: the favourites', and the menu tree's
    while arranging the system categories (docs/menu-editing.md, #241). It
    speaks to the grid's groupedModel (AbstractGroupedModel's gestures);
    what only favourites do - adding an app or a file - only on the
    favourites tab. Sits behind the delegates (z below them so clicks still
    reach icons) and handles three drag flavours:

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
        file favourite, opened with its default app. Inside an open folder
        they go into that folder (#243).
*/

import QtQuick
import dev.xarbit.appgrid.models

import "../controllers"
import "../js/dragzone.js" as DragZone
import "../js/favoriteid.js" as FavoriteId
import "../js/constants.js" as Const

DropArea {
    id: reorderArea

    // The owning GridView. We read its dragSource, favoritesGroupedModel,
    // favoritesActive flag, plus the standard GridView geometry/animation
    // properties.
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
    // on the grouped model (an alphabetical favourites tab has no order).
    enabled: !!grid.favoritesGroupedModel || !!grid.groupedModel

    readonly property DragSource _source: grid.dragSource

    // The grid is bound to the grouped (folders) model. Its order is the folder
    // layout, not KAStats order, so reorder goes through the grouped model
    // (issue #18).
    readonly property bool _grouped: !!grid.groupedModel && grid.model === grid.groupedModel

    // Drag-create (issue #18): while a single app favourite hovers the inner area
    // of another cell, a "fold" arms — dropping then creates a folder (onto an
    // app) or adds to it (onto a folder); the thin outer edges reorder instead.
    // Only an app source folds; a folder source reorders only.
    property int _foldCandidate: -1
    // Spring-loaded fold: the cursor must dwell this long over a target's icon
    // before the fold arms, so a quick pass-over keeps reordering and only a
    // deliberate pause merges (Dolphin/Kickoff spring-loaded folders).
    readonly property int foldDwellMs: Const.DRAG_DWELL_MS
    // Both single and multi drags can fold onto an icon. Where groups hold
    // groups (the menu's, nestedGroups) a group folds into another group too,
    // and folding works inside a group; the favourites' are single level - no
    // folder source, nothing inside a folder (#18).
    readonly property bool _nested: _grouped && grid.groupedModel.nestedGroups
    readonly property bool _folderSource: !!_source && _source.sourceFolderId.length > 0
    readonly property bool _canFold: _grouped
                                     && (_folderSource ? _nested : _sourceId.length > 0)
                                     && (_nested || !grid.groupedModel.canGoBack)

    // Where the dragged apps came from, in the menu's groups: the group
    // open as the drag began ("" the top level; null: no drag of this
    // grid's). Taken up a level on the way (DrillBar), they are dropped
    // where they are not - the menu moves them from there.
    property var _fromPath: null
    property Connections _dragStart: Connections {
        target: reorderArea._source
        function onIsDragInFlightChanged() {
            reorderArea._fromPath = reorderArea._source.isDragInFlight && reorderArea._nested && reorderArea._fromThisGrid()
                ? reorderArea.grid.groupedModel.currentPath : null
        }
    }
    // The drag began on a cell of this grid (not the recents row, nor
    // another view).
    function _fromThisGrid() {
        for (let item = _source.sourceItem; item; item = item.parent) {
            if (item === grid)
                return true
        }
        return false
    }
    // An own drag of apps or a group from another group of the menu than
    // the one open.
    function _fromElsewhere(drag) {
        return _nested && !!_source && _source.isOwnDrag(drag)
            && _fromPath !== null && _fromPath !== grid.groupedModel.currentPath
    }
    // Their drop: into the group held on, into a new group with the app
    // held on, else into the group open - moved from where they came from.
    // A group goes by its path: into the group held on, else the one open.
    function _dropFromElsewhere() {
        const gm = grid.groupedModel
        if (_folderSource) {
            const into = _source.foldTargetFolderId.length > 0 ? _source.foldTargetFolderId : gm.currentPath
            if (into !== _source.sourceFolderId)
                gm.moveFolderInto(_source.sourceFolderId, into)
            return
        }
        const sids = Array.from(_source.draggedStorageIds).filter(sid => !!sid)
        const target = _source.foldTargetStorageId
        if (_source.foldTargetFolderId.length > 0) {
            gm.moveApps(sids, _fromPath, _source.foldTargetFolderId)
        } else if (target.length > 0) {
            const others = sids.filter(sid => sid !== target)
            const made = others.length > 0 ? gm.createFolderFromMembers([target], "") : ""
            if (made)
                gm.moveApps(others, _fromPath, made)
        } else if (gm.acceptsApps(gm.currentPath)) {
            gm.moveApps(sids, _fromPath, gm.currentPath)
        }
    }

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
            return DragZone.NEUTRAL
        const fr = t.foldRect
        return DragZone.zone(pos, { x: t.x + fr.x, y: t.y + fr.y, width: fr.width, height: fr.height },
                             sourceIdx, targetIdx, grid.effectiveColumns)
    }

    // Arm the fold highlight for the candidate row (or clear it when @p index < 0).
    function _armFold(index) {
        const gm = grid.groupedModel
        if (!_source || index < 0 || !gm) {
            if (_source) {
                _source.foldTargetStorageId = ""
                _source.foldTargetFolderId = ""
            }
            return
        }
        // 1 === AbstractGroupedModel.Folder
        const intoFolder = gm.entryTypeAt(index) === AbstractGroupedModel.Folder
        // The favourites' groups off: an app held on another reorders, it
        // makes no group nobody would see.
        if (!intoFolder && gm.groupingEnabled === false) {
            _source.foldTargetStorageId = ""
            _source.foldTargetFolderId = ""
            return
        }
        // No new group where no app goes (the menu's "Lost & Found" open):
        // it would be refused.
        if (!intoFolder && _nested && !gm.acceptsApps(gm.currentPath)) {
            _source.foldTargetStorageId = ""
            _source.foldTargetFolderId = ""
            return
        }
        // A group folds into a group only, never with an app into a new one.
        if (_folderSource && (!intoFolder || gm.folderIdAt(index) === _source.sourceFolderId)) {
            _source.foldTargetStorageId = ""
            _source.foldTargetFolderId = ""
            return
        }
        // Not into a group that takes no app (the menu's "Lost & Found"):
        // one moved in would leave the menu.
        if (intoFolder && !_folderSource && !gm.acceptsApps(gm.folderIdAt(index))) {
            _source.foldTargetStorageId = ""
            _source.foldTargetFolderId = ""
            return
        }
        if (intoFolder) {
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
        // Only the favourites take an app in: elsewhere (the menu's groups)
        // every app is in the menu already.
        if (!grid.favoritesActive || !_source || !_source.isOwnDrag(drag) || !_sourceId)
            return false
        // In any spelling, or in a folder the grid is not showing: still a
        // favourite.
        const gm = grid.favoritesGroupedModel
        return !(gm && gm.isFavorite(FavoriteId.toPrefixed(_sourceId)))
    }

    // Multi-drag (selection of 2+ favorites) is treated as drag-OUT only.
    // Internal reorder of N items has ambiguous semantics (non-contiguous
    // selection, where do the gaps land?) and most file managers behave the
    // same way: multi-select drag-within stays put, drag-out moves all.
    readonly property bool _isMultiDrag: _source && _source.sourceStorageIds
                                         && _source.sourceStorageIds.length > 1

    // The favourite ids a drag from another program carries, by the one
    // rule (FavoriteId::ofDroppedUrl): an installed app's .desktop as that
    // app; any other local file - a .desktop file elsewhere too, which
    // runs only as KDE allows (#243) - as its URL. The rest is left out.
    function _externalIds(drag) {
        const gm = grid.favoritesGroupedModel
        const ids = []
        for (const url of drag.urls) {
            const id = gm ? gm.dropIdOf(url.toString()) : ""
            if (id)
                ids.push(id)
        }
        return ids
    }

    // The fold, whatever was dragged (#18; from outside too, #243): @p sids
    // go - favourited by the folder if they are not yet - into the folder
    // @p folderId - one already a member stays where it is, one from the
    // top level or another folder moves in - or, onto the app @p targetSid,
    // into a new folder with it. The app alone onto itself makes none.
    function _foldInto(sids, folderId, targetSid) {
        const gm = grid.groupedModel
        if (folderId) {
            for (const sid of sids) {
                if (gm.folderOfMember(sid) !== folderId)
                    gm.addToFolder(folderId, sid)
            }
            return
        }
        const others = sids.filter(sid => sid !== targetSid)
        if (others.length > 0)
            // The favourites' a group, the menu's (nestedGroups) a category:
            // its own word for it.
            gm.createFolderFromMembers([targetSid].concat(others), gm.nestedGroups ? "" : i18nd("dev.xarbit.appgrid", "New Group"))
    }

    // Favourite each dropped external URL (_externalIds) not yet one, after
    // the arrangement; with @p folderId (the open folder, or one held on) or
    // @p targetSid (an app held on) they fold in (_foldInto). Returns how
    // many the drop took.
    function _addExternalUrls(drag, folderId, targetSid) {
        if (!drag.hasUrls || !grid.favoritesActive)
            return 0
        const ids = _externalIds(drag)
        if (folderId || targetSid)
            _foldInto(ids.map(id => FavoriteId.stripPrefix(id)), folderId, targetSid)
        else if (ids.length > 0)
            grid.favoritesGroupedModel.addFavorites(ids)
        return ids.length
    }

    onEntered: drag => {
        // No tab auto-switch: an unsolicited tab flip during a drag is
        // jarring. The user reaches the favorites tab by hovering its tab
        // button (CategoryBar handles drag-hover switch).
    }

    // Leaving without a drop: the session's rows return to the layout as it
    // was (nothing was saved).
    onExited: {
        if (grid.groupedModel)
            grid.groupedModel.cancelDrag()
        _clearFold()
    }
    // The grid goes mid-drag (the launcher closes): the rows go back too.
    Component.onDestruction: {
        if (grid.groupedModel)
            grid.groupedModel.cancelDrag()
    }

    // Open the model's drag session for this drag, once: an app or folder of
    // this grid, or an app dragged in from elsewhere (shown at @p row).
    function _beginSession(drag, row) {
        const gm = grid.groupedModel
        if (gm.dragging)
            return true
        if (_isAddFromOtherTab(drag))
            return grid.favoritesGroupedModel.beginDragNew(_sourceId, row)
        const from = _source.sourceFolderId.length > 0
            ? gm.indexOfFolder(_source.sourceFolderId)
            : gm.indexOfApp(FavoriteId.toPrefixed(_sourceId))
        return from >= 0 && gm.beginDrag(from)
    }

    // A drag from another program over the top level: a folder's or an
    // app's icon, held on for a moment (foldDwellMs), lights up and takes
    // the files the drag carries, the way a favourite of this grid folds
    // into it (#243). False when the drag is not one to take.
    function _externalHover(drag) {
        const gm = grid.favoritesGroupedModel
        // No favourites (General - Features): the menu's grid is grouped
        // too.
        if (!_source || !_grouped || !grid.favoritesActive || !gm || gm.canGoBack
                || !drag.hasUrls || _externalIds(drag).length === 0) {
            _clearFold()
            return false
        }
        const p = mapToItem(grid.contentItem, drag.x, drag.y)
        const target = grid.indexAt(p.x, p.y)
        if (target >= 0 && _dragZone(p, target, -1) === DragZone.FOLD) {
            if (_foldCandidate !== target) {
                _foldCandidate = target
                _armFold(-1)
                foldDwellTimer.restart()
            }
        } else {
            _clearFold()
        }
        drag.accept(Qt.CopyAction)
        return true
    }

    onPositionChanged: drag => {
        if (_source && !_source.isOwnDrag(drag)) {
            _externalHover(drag)
            return
        }
        if (!_source || !_grouped)
            return
        // Hovering a target's icon arms a fold (single or multi); anywhere
        // else swaps live (single drag). A non-favourite (add-from-other-tab)
        // is added on drop instead.
        const gm = grid.groupedModel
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
    }

    // The drop: fold onto an armed target, else commit the session (the
    // reorder, or the app dragged in, favourited where it was dropped).
    function _handleGroupedDrop(drag) {
        const gm = grid.groupedModel
        if (!gm)
            return
        const isNew = _isAddFromOtherTab(drag)
        // Where files from another program go (#243): the open folder, or
        // the folder or app held on (_externalHover), else the top level.
        // Read now: the fold is cleared below.
        const externalFolder = gm.canGoBack ? gm.currentPath : (_source ? _source.foldTargetFolderId : "")
        const externalTarget = !gm.canGoBack && _source ? _source.foldTargetStorageId : ""
        // Taken up out of another group: moved from there.
        if (_fromElsewhere(drag)) {
            gm.cancelDrag()
            _dropFromElsewhere()
            _clearFold()
            drag.accept(Qt.MoveAction)
            return
        }
        // Armed fold -> add the dragged favourite(s) to the target folder, or make
        // a new folder from the target app + the dragged one(s). Single or multi.
        if (_canFold && (_source.foldTargetFolderId.length > 0 || _source.foldTargetStorageId.length > 0)) {
            gm.cancelDrag()
            if (_folderSource)
                gm.moveFolderInto(_source.sourceFolderId, _source.foldTargetFolderId)
            else
                _foldInto(Array.from(_source.draggedStorageIds), _source.foldTargetFolderId, _source.foldTargetStorageId)
            _clearFold()
            drag.accept(Qt.MoveAction)
            return
        }
        _clearFold()
        if (gm.dragging) {
            gm.commitDrag()
            drag.accept(isNew ? Qt.CopyAction : Qt.MoveAction)
            return
        }
        // No session (a multi-drag, or dropped before it moved here): favourite
        // what isn't yet; new ones show after the arrangement.
        if (_source && _source.isOwnDrag(drag) && grid.favoritesActive) {
            const ids = Array.from(_source.draggedStorageIds).filter(s => !!s)
            grid.favoritesGroupedModel.addFavorites(ids.map(s => FavoriteId.toPrefixed(s)))
            drag.accept(Qt.CopyAction)
            return
        }
        if (_addExternalUrls(drag, externalFolder, externalTarget) > 0)
            drag.accept(Qt.CopyAction)
    }

    onDropped: drag => {
        // Stop the dwell now so it can't fire after the drop and arm a stale fold;
        // any fold already armed stays set for the drop handlers below.
        foldDwellTimer.stop()
        if (_grouped)
            _handleGroupedDrop(drag)
    }
}
