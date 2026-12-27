/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Coverage for GridSelection.qml: the recents row and the grid share one
    index space, grid indices are offset past the recents, and nothing is
    selected while the grid has multi-selection off.
*/

import QtQuick
import QtTest

TestCase {
    name: "GridSelection"

    QtObject {
        id: appsStub
        property var recentApps: ["r0", "r1"]
        signal modelReset()
        // GridHost.recentApps' lookup.
        function storageIdAt(i) { return recentApps[i] || "" }
        function getByStorageId(sid) { return ({ desktopFile: "/apps/" + sid + ".desktop", iconName: sid + "-icon" }) }
    }

    function make(props) {
        var c = Qt.createComponent("../../package/contents/ui/controllers/GridSelection.qml")
        verify(c.status === Component.Ready, "load error: " + c.errorString())
        var p = { active: true, appsModel: appsStub, recentApps: appsStub, recentCount: 2, itemCount: 3,
                  gridSidAt: function(i) { return ["g0", "g1", "g2"][i] || "" } }
        for (let k in props || {}) p[k] = props[k]
        return createTemporaryObject(c, null, p)
    }

    // Enter launches a selection of several apps in bulk, else the cursor's
    // entry. The selection stays for the bulk launch: its confirmation can
    // be cancelled, and a launch closes the launcher, whose next opening
    // clears it (resetView) - cleared at once, Cancel lost it (review
    // 2026-12-27, E2-DS).
    function test_activateLaunchesTheSelectionOrTheCursor() {
        var s = make()
        var many = []
        var current = 0
        s.toggleSelectionAt(0)
        s.toggleSelectionAt(2)
        s.activate(sids => { many = sids }, () => { ++current })
        compare(many.sort().join(","), "g0,g2")
        compare(current, 0)
        compare(s.sidList().sort().join(","), "g0,g2", "selection kept for the confirmation")

        s.clear()
        many = []
        s.toggleSelectionAt(1)
        s.activate(sids => { many = sids }, () => { ++current })
        compare(many.length, 0, "one selected app is the cursor's launch")
        compare(current, 1)
        compare(s.sidList().length, 0, "selection cleared")
    }

    // The recents fill in (or change with the width) after a grid tile was
    // toggled: the anchor stays on that tile, and Shift+click ranges from it
    // (review 2026-12-13, E4-DS).
    function test_theAnchorFollowsTheRecentsRow() {
        var s = make({ recentCount: 0, itemCount: 3 })
        s.toggleSelectionAt(1)
        compare(s.anchorSid, "g1")
        s.recentCount = 2
        compare(s.anchorSid, "g1")
        s.rangeSelectTo(2)
        compare(s.sidList().sort().join(","), "g1,g2")
        // A recent as anchor, no longer shown: no anchor.
        s.clear()
        s.applyRecentClickModifiers({ modifiers: Qt.ControlModifier }, 1)
        compare(s.anchorSid, "r1")
        s.recentCount = 1
        compare(s.anchor, -1)
    }

    // The recents reorder at the same count (a launch, here or in another
    // launcher): the anchor stays on its app, not on its old place (review
    // 2026-12-14, E13-DS).
    function test_theAnchorStaysOnItsRecentWhenTheRowReorders() {
        var s = make()
        s.applyRecentClickModifiers({ modifiers: Qt.ControlModifier }, 1)
        compare(s.anchorSid, "r1")
        appsStub.recentApps = ["r1", "r0"]
        appsStub.modelReset()
        compare(s.anchor, 0)
        compare(s.anchorSid, "r1")
        appsStub.recentApps = ["r0", "r1"]
        appsStub.modelReset()
    }

    // The grid's rows change under the anchor too - an app installed above
    // it, a re-sort: it stays on its app (review 2026-12-14 second round,
    // E1-GLM; it stayed on the index, another app).
    QtObject {
        id: gridStub
        property var sids: ["g0", "g1", "g2"]
        signal modelReset()
    }
    function test_theAnchorStaysOnItsAppWhenTheGridChanges() {
        gridStub.sids = ["g0", "g1", "g2"]
        var s = make({ gridModel: gridStub, gridSidAt: function(i) { return gridStub.sids[i] || "" } })
        s.applyClickModifiers({ modifiers: Qt.ControlModifier }, 2)
        compare(s.anchorSid, "g2")
        gridStub.sids = ["gx", "g0", "g1", "g2"]
        s.itemCount = 4
        compare(s.anchor, 5, "an app installed above it")
        gridStub.sids = ["g2", "gx", "g0", "g1"]
        gridStub.modelReset()
        compare(s.anchor, 2, "re-sorted at the same count")
        compare(s.anchorSid, "g2")
    }

    // Space on a highlighted recent selects it, at its own index (review
    // 2026-12-14, F14-GLM).
    function test_aRecentToggles() {
        var s = make()
        s.toggleRecentAt(1)
        verify(s.contains("r1"))
        s.toggleRecentAt(1)
        verify(!s.contains("r1"))
        s.toggleRecentAt(5) // past the recents: nothing
        compare(s.selectionCount, 0)
    }

    function test_sharedIndexSpace() {
        var s = make()
        compare(s.gridCount, 5)
        compare(s.sidAt(0), "r0")
        compare(s.sidAt(2), "g0")
        compare(s.sidAt(4), "g2")
        compare(s.sidAt(-1), "")
    }

    function test_gridIndicesAreOffset() {
        var s = make()
        s.toggleSelectionAt(1)
        compare(s.sidList().join(","), "g1")
        compare(s.anchor, 3)
        s.rangeSelectTo(2)
        compare(s.sidList().sort().join(","), "g1,g2")
    }

    function test_virtualIndexFollowsTheCursor() {
        var s = make({ recentIndex: 1 })
        compare(s.virtualIndex, 1)
        s.recentIndex = -1
        s.currentIndex = 2
        compare(s.virtualIndex, 4)
        s.currentIndex = -1
        compare(s.virtualIndex, -1)
    }

    function test_selectAllSpansRecentsAndGrid() {
        var s = make({ currentIndex: 0 })
        s.selectAllVisible()
        compare(s.selectionCount, 5)
        compare(s.selectedUrls.length, 5)
        compare(s.selectedIcons[0].indexOf("-icon") > 0, true)
        s.clear()
        compare(s.selectedUrls.length, 0, "the lists follow the selection")
    }

    function test_inactiveSelectsNothing() {
        var s = make({ active: false })
        s.toggleSelectionAt(0)
        s.toggleSelectionBySid("g1")
        s.selectAllVisible()
        verify(!s.applyClickModifiers({ modifiers: Qt.ControlModifier }, 0))
        compare(s.selectionCount, 0)
    }

    function test_modifierClicks() {
        var s = make()
        verify(s.applyClickModifiers({ modifiers: Qt.ControlModifier }, 0))
        verify(s.applyRecentClickModifiers({ modifiers: Qt.ControlModifier }, 1))
        compare(s.sidList().sort().join(","), "g0,r1")
        verify(!s.applyClickModifiers({ modifiers: Qt.NoModifier }, 2))
    }
}
