/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Shared drill-in-place selection logic for a navigable grouped model (the
    favourites folders #18 and the kmenuedit menu tree #201) bound to an
    AppGridView. One place so both views behave identically:

    - On a level change, only manage selection while the grid holds keyboard
      focus (the user is navigating): going back lands on the folder just left
      (up several levels at once, on the one on the way to it), going deeper
      on the first entry. A mouse / category-bar switch leaves focus
      on the search field with nothing preselected, like the flat views.
    - Keeps an explicit `canGoBack` mirror; a chained `model.canGoBack` binding
      isn't reliably reactive, and the variants' Escape Shortcut depends on it.
*/

import QtQuick

QtObject {
    id: nav

    // A navigable grouped model: canGoBack / currentPath / goBack() / indexOfFolder().
    property var model: null
    // The AppGridView showing it.
    property var grid: null
    // Only manage selection when this is the active view (the favourites grid is
    // shared with All / category, so it gates on the favourites tab).
    property bool active: true

    readonly property bool canGoBack: _canGoBack
    property bool _canGoBack: false
    property string _prevPath: ""

    function goBack() {
        if (model && model.canGoBack)
            model.goBack()
    }

    // Clear navigation memory + the grid's scroll/selection (on close, so the next
    // open starts clean instead of flashing the last folder).
    function reset() {
        _prevPath = ""
        _canGoBack = false
        if (grid) {
            grid.currentIndex = -1
            grid.contentY = grid.originY
        }
    }

    property Connections _conn: Connections {
        target: nav.model
        ignoreUnknownSignals: true
        function onPathChanged() {
            const m = nav.model
            const newPath = m ? m.currentPath : ""
            const canGoBack = !!m && m.canGoBack
            if (nav.active && nav.grid) {
                // A selection is of the level it was made on: kept, Enter in
                // the folder launched apps of the level left.
                if (nav.grid.selection)
                    nav.grid.selection.clear()
                // Keyboard: the grid has focus and the last input was a key.
                // Inside a folder the grid always has focus (below), so focus
                // alone took a swipe back for the keyboard.
                if (nav.grid.activeFocus && nav.grid.keyboardDriven) {
                    // Keyboard nav: going back (shorter prefix path) re-selects the
                    // folder just left - or, up more than a level at once (a
                    // crumb), the one on the way to it; going deeper selects the
                    // first entry. Snap the highlight so it lands on the cell
                    // instead of sliding.
                    let idx = 0
                    const prev = nav._prevPath
                    if (nav.grid.count > 0 && prev.length > newPath.length && prev.indexOf(newPath) === 0) {
                        idx = m.indexOfFolder(prev)
                        const cut = prev.indexOf("/", newPath.length)
                        if (idx < 0 && cut >= 0)
                            idx = m.indexOfFolder(prev.slice(0, cut + 1))
                        idx = Math.max(0, idx)
                    }
                    nav.grid.selectSnapped(nav.grid.count > 0 ? idx : -1)
                } else {
                    nav.grid.currentIndex = -1
                }
                // Inside a folder the grid must hold focus so Esc climbs out and
                // arrows work — even when the folder was opened by mouse (no
                // preselect then). At the top level focus is left alone, so a
                // category-bar switch keeps the search field.
                if (canGoBack)
                    nav.grid.forceActiveFocus()
            }
            nav._prevPath = newPath
            nav._canGoBack = canGoBack
        }
    }
}
