/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    DrillNavigator: where the selection lands on a level change - back on the
    folder just left, deeper on the first entry, nothing without keyboard
    focus - and focus taken inside a folder.
*/

import QtQuick
import QtTest

TestCase {
    id: testCase
    name: "DrillNavigator"

    QtObject {
        id: model
        signal pathChanged()
        property string currentPath: ""
        property bool canGoBack: currentPath.length > 0
        property int backs: 0
        function goBack() { backs++ }
        function indexOfFolder(path) { return path === "games" ? 3 : path === "Games/Arcade/" ? 2 : -1 }
        function go(path) { currentPath = path; pathChanged() }
    }
    QtObject {
        id: grid
        property bool activeFocus: false
        property bool keyboardDriven: false
        property int count: 5
        property int currentIndex: -1
        property real contentY: 40
        property real originY: 0
        property int focusTaken: 0
        property QtObject selection: QtObject {
            property int cleared: 0
            function clear() { cleared++ }
        }
        function selectSnapped(i) { currentIndex = i }
        function forceActiveFocus() { focusTaken++ }
    }

    function make() {
        const c = Qt.createComponent("../../package/contents/ui/controllers/DrillNavigator.qml")
        verify(c.status === Component.Ready, c.errorString())
        model.currentPath = ""
        grid.activeFocus = false
        grid.keyboardDriven = false
        grid.currentIndex = -1
        grid.focusTaken = 0
        grid.selection.cleared = 0
        return createTemporaryObject(c, testCase, { model: model, grid: grid })
    }

    function test_keyboardDeeperSelectsTheFirstBackTheFolderLeft() {
        const n = make()
        grid.activeFocus = true
        grid.keyboardDriven = true
        model.go("games")
        compare(grid.currentIndex, 0)
        verify(n.canGoBack)
        compare(grid.focusTaken, 1)
        model.go("")
        compare(grid.currentIndex, 3, "back on the folder just left")
        verify(!n.canGoBack)
        compare(grid.focusTaken, 1, "the top level leaves focus alone")
    }

    // Up more than a level at once (a crumb of the header): the folder on
    // the way to the one left is selected.
    function test_keyboardUpLevelsSelectsTheFolderOnTheWay() {
        make()
        grid.activeFocus = true
        grid.keyboardDriven = true
        model.go("Games/Arcade/Pinball/")
        model.go("Games/")
        compare(grid.currentIndex, 2)
    }

    // Opened by mouse: nothing preselected, but the grid takes focus inside
    // the folder so Esc climbs out.
    function test_mouseSelectsNothingButFocusesInside() {
        make()
        model.go("games")
        compare(grid.currentIndex, -1)
        compare(grid.focusTaken, 1)
    }

    // Inside a folder the grid holds focus (for Esc), so
    // focus says nothing of the input. A swipe back out, and a tap into the
    // folder again, select nothing: only a key does.
    function test_aSwipeOutAndATapInSelectNothing() {
        make()
        model.go("games") // tapped open: the grid takes focus
        grid.activeFocus = true
        model.go("") // swiped back
        compare(grid.currentIndex, -1, "no folder selected on the way out")
        grid.currentIndex = 2 // the tap records the folder tile
        model.go("games") // tapped open again
        compare(grid.currentIndex, -1, "no cell selected inside")
    }

    // A selection made on one level is not the next level's.
    function test_aLevelChangeClearsTheSelection() {
        make()
        model.go("games")
        compare(grid.selection.cleared, 1)
        model.go("")
        compare(grid.selection.cleared, 2)
    }

    function test_resetForgetsAndScrollsHome() {
        const n = make()
        model.go("games")
        n.reset()
        verify(!n.canGoBack)
        compare(grid.contentY, 0)
        n.goBack()
        compare(model.backs, 1)
    }
}
