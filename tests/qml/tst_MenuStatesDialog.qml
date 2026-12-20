/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    "Restore an earlier menu…": the saved states newest first, each with what
    was changed after it in plain words; the one chosen is restored, and only
    one chosen.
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
            { id: "d", when: new Date(2026, 11, 19, 22, 40), first: false, current: true, changes: ["Restored the menu of 12/19/26 9:12 PM"] },
            { id: "b", when: new Date(2026, 11, 19, 22, 30), first: false, current: false, changes: ["Moved Chess from Games to Office", "Renamed Games to Spiele"] },
            { id: "c", when: new Date(2026, 11, 19, 22, 10), first: false, current: false, changes: [] },
            { id: "first-a", when: new Date(2026, 11, 19, 21, 12), first: true, current: false, changes: ["Made the category Retro in Games"] }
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
        compare(d.states.length, 4)
        compare(d.changesText(d.states[1]), "Moved Chess from Games to Office\nRenamed Games to Spiele", "what was changed after it")
        compare(d.changesText(d.states[2]), "What was changed after it was not noted.", "saved before notes were kept")
        verify(d.titleText(d.states[3]).endsWith("– before AppGrid’s first change"))
        // The menu as it is now: said so, and not chosen.
        const list = findChild(d.contentItem, "statesList")
        tryVerify(() => list.itemAtIndex(0) !== null)
        verify(findChild(list.itemAtIndex(0), "currentNote").visible)
        verify(!findChild(list.itemAtIndex(1), "currentNote").visible)
        verify(list.itemAtIndex(0).Accessible.name.includes("This is the menu as it is now."))
        mouseClick(list.itemAtIndex(0))
        compare(d.chosenId, "")
        mouseClick(list.itemAtIndex(1))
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
