/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    "Restore an earlier menu…": the saved states newest first, by date and
    time; the one chosen is restored, and only one chosen.
*/

import QtQuick
import QtTest

import "../../package/contents/ui/config"

TestCase {
    id: testCase
    name: "MenuStatesDialog"
    width: 600
    height: 600
    when: windowShown

    QtObject {
        id: treeStub
        property var restored: []
        property var states: [
            { id: "b", when: new Date(2026, 11, 19, 22, 30), first: false },
            { id: "c", when: new Date(2026, 11, 19, 22, 10), first: false },
            { id: "first-a", when: new Date(2026, 11, 19, 21, 12), first: true }
        ]
        function savedStates() { return states }
        function restoreState(id) { restored.push(id); return true }
    }

    Component {
        id: dialogComponent
        MenuStatesDialog { menuTree: treeStub }
    }

    function test_aStateIsChosenAndRestored() {
        treeStub.restored = []
        const d = createTemporaryObject(dialogComponent, testCase)
        d.open()
        tryCompare(d, "opened", true)
        compare(d.states.length, 3)
        // By date and time only; the first one marked.
        verify(!d.titleText(d.states[0]).includes("–"))
        verify(d.titleText(d.states[2]).endsWith("– before AppGrid’s first change"))
        const list = findChild(d.contentItem, "statesList")
        tryVerify(() => list.itemAtIndex(0) !== null)
        compare(list.itemAtIndex(2).text, d.titleText(d.states[2]))
        mouseClick(list.itemAtIndex(0))
        compare(d.chosenId, "b")
        d.chosenId = ""
        verify(!findChild(d.contentItem, "noStates").visible)
        const restore = d.customFooterActions[0]
        verify(!restore.enabled, "none chosen: nothing to restore")
        d.chosenId = "c"
        verify(restore.enabled)
        restore.trigger()
        compare(treeStub.restored, ["c"])
        tryCompare(d, "opened", false)
        // Opened again: chosen anew.
        d.open()
        tryCompare(d, "opened", true)
        compare(d.chosenId, "")
    }

    // By keyboard alone: Tab to the list, the arrows choose (review
    // 2026-12-21, F1-U2).
    function test_aStateIsChosenByKeyboard() {
        treeStub.restored = []
        const d = createTemporaryObject(dialogComponent, testCase)
        d.open()
        tryCompare(d, "opened", true)
        const list = findChild(d.contentItem, "statesList")
        tryVerify(() => list.itemAtIndex(0) !== null)
        compare(d.chosenId, "", "none chosen before the list is reached")
        for (let i = 0; i < 6 && !list.activeFocus; ++i)
            keyClick(Qt.Key_Tab)
        verify(list.activeFocus, "Tab reaches the list")
        compare(d.chosenId, "b")
        keyClick(Qt.Key_Down)
        compare(d.chosenId, "c")
        verify(list.itemAtIndex(1).highlighted)
        keyClick(Qt.Key_Up)
        compare(d.chosenId, "b")
        // On to the buttons with the choice kept.
        keyClick(Qt.Key_Tab)
        verify(!list.activeFocus)
        compare(d.chosenId, "b")
        d.customFooterActions[0].trigger()
        compare(treeStub.restored, ["b"])
    }

    function test_noStateYet() {
        const saved = treeStub.states
        treeStub.states = []
        const d = createTemporaryObject(dialogComponent, testCase)
        d.open()
        tryCompare(d, "opened", true)
        verify(findChild(d.contentItem, "noStates").visible)
        treeStub.states = saved
    }
}
