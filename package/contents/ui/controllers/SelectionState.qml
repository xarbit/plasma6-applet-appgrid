/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Shared multi-selection state for the grid views (AppGridView and
    CategoryGridView). Each view instantiates one as a child and supplies
    a `sidAt(index)` callback plus a live `gridCount` binding. The state
    object — `sids` (sid → true map) plus `anchor` index — drives the
    Ctrl/Shift+click, Shift+Arrow, and Ctrl+A flows, and is read by
    AppIconDelegate to show the selection halo and ✓ badge.

    Why a map keyed by storageId rather than an Array of indices:
      * Selection survives reorder of the underlying model — KAStats
        favorites can be drag-reordered while items stay selected.
      * O(1) membership for the per-delegate `selected` binding, which
        re-evaluates for every visible item on every selection change.

    Mutation pattern: helpers build a fresh `sids` object and reassign
    `selectionSids` whole, so QML bindings observe the change. In-place
    mutation would not trip the property-changed signal.
*/

import QtQuick
import "../js/fileurl.js" as FileUrl

Item {
    id: selection

    // Callable: maps a flat grid index to the app's storageId. Returns ""
    // for invalid indices. Owner must supply — without it the range/select-
    // all operations cannot resolve which apps to mark.
    property var sidAt: function(idx) { return "" }
    // Live total item count for the grid (visible apps). selectAll iterates
    // [0, gridCount); range clamps to it.
    property int gridCount: 0

    // The selection itself: { storageId: true, … }. Reassigned (not mutated)
    // so QML re-evaluates bindings that read it.
    property var selectionSids: ({})
    // Index of the last toggle (Ctrl+click / Space) — pivot for Shift+click
    // and Shift+Arrow range selection. -1 = no anchor.
    property int anchor: -1
    // The app at the anchor: what a cell compares itself with to show the
    // pivot, whatever index space the cell counts in (review 2026-12-13,
    // E4-DS: the grid's cells compared their own index with the anchor's,
    // which counts the recents first).
    readonly property string anchorSid: anchor >= 0 ? sidAt(anchor) : ""
    // The selection as it was when the anchor was set: a Shift range is this
    // plus anchor..target, so walking back toward the anchor shrinks it again,
    // as in Dolphin (review 2026-12-13, E4-GLM).
    property var _rangeBase: ({})
    function _setAnchor(index) {
        anchor = index
        _rangeBase = selectionSids
    }

    // Cached count maintained by the mutation helpers below. Previously a
    // derived property that ran `for...in selectionSids` on every read —
    // and every AppIconDelegate's `selectionAnchor` binding reads it, so a
    // 300-delegate viewport ate O(N_selected × 300) loop iterations per
    // toggle. Now O(1) reads from a tracked integer.
    property int selectionCount: 0

    function contains(sid) {
        return sid && selectionSids[sid] === true
    }

    // The selected storage ids, worked out once per selection change (a
    // binding caches; every selected cell and the recents row read this
    // rather than walking selectionSids themselves - k cells x k entries per
    // click, before).
    readonly property var selectedSids: {
        const arr = []
        for (const k in selectionSids) if (selectionSids[k]) arr.push(k)
        return arr
    }

    function sidList() {
        return selectedSids.slice()
    }

    // Direct sid toggle — used when the caller already has a storageId
    // (e.g. the right-click menu's "Add to selection" item) and cannot
    // resolve a grid index. Pass -1 for anchorIdx to leave the anchor
    // unchanged from its current value when no meaningful index is known.
    function toggleSid(sid, anchorIdx) {
        if (!sid) return
        var copy = Object.assign({}, selectionSids)
        if (copy[sid]) {
            delete copy[sid]
            --selectionCount
        } else {
            copy[sid] = true
            ++selectionCount
        }
        selectionSids = copy
        if (anchorIdx !== undefined && anchorIdx >= 0) {
            _setAnchor(anchorIdx)
        } else {
            // The anchor stays: what joined or left the selection joins or
            // leaves the range's base too, or the next Shift range dropped
            // an app added through "Add to Selection" (review 2026-12-15,
            // E1-SO).
            const base = Object.assign({}, _rangeBase)
            if (copy[sid])
                base[sid] = true
            else
                delete base[sid]
            _rangeBase = base
        }
    }

    function toggleAt(idx) {
        toggleSid(sidAt(idx), idx)
    }

    function rangeTo(idx) {
        if (idx < 0 || idx >= gridCount) return
        // No anchor yet (the app came in through "Add to Selection"): select
        // it and make it the anchor - a toggle deselected an app the user had
        // just added (review 2026-12-14, E3-GLM).
        if (anchor < 0) {
            const sid = sidAt(idx)
            if (sid && !selectionSids[sid]) {
                const added = Object.assign({}, selectionSids)
                added[sid] = true
                selectionSids = added
                ++selectionCount
            }
            _setAnchor(idx)
            return
        }
        const lo = Math.min(anchor, idx)
        const hi = Math.max(anchor, idx)
        var copy = Object.assign({}, _rangeBase)
        for (let i = lo; i <= hi; ++i) {
            const sid = sidAt(i)
            if (sid)
                copy[sid] = true
        }
        selectionSids = copy
        selectionCount = Object.keys(copy).length
    }

    function selectAll(currentIdx) {
        var copy = {}
        var n = 0
        for (let i = 0; i < gridCount; ++i) {
            const sid = sidAt(i)
            if (sid && !copy[sid]) {
                copy[sid] = true
                ++n
            }
        }
        selectionSids = copy
        selectionCount = n
        // Everything is the range's base: a Shift range after Ctrl+A kept
        // only the range (E1-SO).
        if (anchor < 0)
            _setAnchor(currentIdx >= 0 ? currentIdx : 0)
        else
            _rangeBase = copy
    }

    function clear() {
        if (selectionCount === 0 && anchor < 0) return
        selectionSids = ({})
        selectionCount = 0
        anchor = -1
        _rangeBase = ({})
    }

    // Esc clears any pending selection. Returns true if the key was
    // consumed (selection existed) so the caller can stop event propagation;
    // false lets the event bubble to the window's close handler. An anchor
    // left with nothing selected shows nothing: it goes, and Esc goes on
    // (review 2026-12-22, E2).
    function consumeEscape() {
        const shown = selectionCount > 0
        clear()
        return shown
    }

    // Apply Ctrl / Shift modifier semantics to a left-click. Returns true if
    // the click was consumed (toggle or range select), false for a plain
    // click that should fall through to launch. Centralises the modifier
    // branching that would otherwise duplicate across every view delegate.
    function applyModClick(mouse, idx) {
        if (mouse.modifiers & Qt.ControlModifier) { toggleAt(idx); return true }
        if (mouse.modifiers & Qt.ShiftModifier)   { rangeTo(idx);  return true }
        return false
    }

    // Drive an arrow-key navigation step that may double as a Shift-extend
    // of the selection. With Shift held: anchor is fixed (set lazily from
    // the pre-move cursor), the caller's `moveFn` advances the cursor, and
    // the new cursor index extends the range. Without Shift: the cursor
    // moves and the selection stays. Callers stay terse:
    //
    //     selection.extendOrMove(event,
    //         function() { moveCurrentIndexDown() },
    //         function() { return currentIndex })
    function extendOrMove(event, moveFn, currentIdxFn) {
        const shift = (event.modifiers & Qt.ShiftModifier) !== 0
        if (shift) {
            if (anchor < 0) _setAnchor(currentIdxFn())
            moveFn()
            rangeTo(currentIdxFn())
        } else {
            // Plain arrow just moves the cursor — selection stays put.
            // Matches Dolphin/Nautilus: arrow past a selected item leaves
            // it selected so the user can build up selection via Space and
            // arrow-walking without losing items.
            moveFn()
        }
    }

    // Parallel list of file:// URLs for the currently selected apps. The
    // model lookup lives here (rather than at each view) so all callers
    // resolve URLs the same way. `appsModel` must expose
    // `getByStorageId(sid) -> { desktopFile, … }` (AppFilterModel does).
    function desktopFileUrls(appsModel) {
        var urls = []
        if (!appsModel) return urls
        const sids = sidList()
        for (let i = 0; i < sids.length; ++i) {
            const a = appsModel.getByStorageId(sids[i])
            // Percent-encode each segment: "#", "?" and "%" in a file name
            // (Wine and Steam entries carry program titles) would otherwise
            // start a fragment or query and name another file.
            if (a && a.desktopFile)
                urls.push(FileUrl.toFileUrl(a.desktopFile))
        }
        return urls
    }

    // Parallel list of icon name strings (e.g. "firefox") for the selected
    // apps. Consumed by DragSource to render the multi-drag stack preview.
    function iconNames(appsModel) {
        var icons = []
        if (!appsModel) return icons
        const sids = sidList()
        for (let i = 0; i < sids.length; ++i) {
            const a = appsModel.getByStorageId(sids[i])
            if (a && a.iconName) icons.push(a.iconName)
        }
        return icons
    }
}
