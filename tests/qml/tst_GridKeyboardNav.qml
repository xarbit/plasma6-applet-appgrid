/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Coverage for GridKeyboardNav.qml's arrow handling, shared by both grids:
    the cursor it asks for, leaving for the search field, Alt paging and
    Shift extending the selection; and its other keys (handleKey).
*/

import QtQuick
import QtTest

import "../../package/contents/ui/controllers"

TestCase {
    id: testCase
    name: "GridKeyboardNav"

    property var extended: []

    QtObject {
        id: selectionStub
        property int virtualIndex: 0
        property var toggled: []
        function toggleRecentAt(i) { toggled.push("recent " + i) }
        function toggleSelectionAt(i) { toggled.push("cell " + i) }
        function extendOrMove(event, moveFn, indexFn) {
            moveFn()
            testCase.extended.push(indexFn())
        }
    }

    Component {
        id: navComponent
        GridKeyboardNav {
            recentCount: 0
            gridCount: 10
            columns: 4
            selection: selectionStub
        }
    }

    SignalSpy { id: cursorSpy; signalName: "cursorRequested" }
    SignalSpy { id: exitSpy; signalName: "exitRequested" }
    SignalSpy { id: pageSpy; signalName: "categoryNavRequested" }

    function make(props) {
        var nav = createTemporaryObject(navComponent, testCase, props || {})
        cursorSpy.target = nav; exitSpy.target = nav; pageSpy.target = nav
        cursorSpy.clear(); exitSpy.clear(); pageSpy.clear()
        extended = []
        return nav
    }
    function key(k, modifiers) { return ({ key: k, modifiers: modifiers || 0, accepted: false }) }

    // Home/End and the page keys move through the grid (review 2026-12-14,
    // F12-GLM): 10 apps, 4 columns, a page of 2 rows.
    function test_homeEndAndPageKeys() {
        var nav = make({ gridIndex: 5, pageRows: 2 })
        var e = key(Qt.Key_Home)
        verify(nav.handleJump(e))
        verify(e.accepted)
        compare(cursorSpy.signalArguments[0][1], 0)
        nav.handleJump(key(Qt.Key_End))
        compare(cursorSpy.signalArguments[1][1], 9)
        nav.gridIndex = 1
        nav.handleJump(key(Qt.Key_PageDown))
        compare(cursorSpy.signalArguments[2][1], 9, "two rows down")
        nav.gridIndex = 9
        nav.handleJump(key(Qt.Key_PageUp))
        compare(cursorSpy.signalArguments[3][1], 1, "two rows up")
        nav.gridIndex = 1
        nav.handleJump(key(Qt.Key_PageUp))
        compare(cursorSpy.signalArguments[4][1], 1, "the top row stops it, not the search field")
        compare(exitSpy.count, 0)
        verify(!nav.handleJump(key(Qt.Key_A)), "other keys are not taken")
    }

    function test_arrowsMoveTheCursor() {
        var nav = make({ gridIndex: 5 })
        var e = key(Qt.Key_Down)
        nav.handleArrow(e)
        verify(e.accepted)
        compare(cursorSpy.signalArguments[0][0], -1)
        compare(cursorSpy.signalArguments[0][1], 9)
    }

    function test_upFromTheTopRowLeaves() {
        var nav = make({ gridIndex: 2 })
        nav.handleArrow(key(Qt.Key_Up))
        compare(exitSpy.count, 1)
        compare(cursorSpy.count, 0)
    }

    function test_altPagesTheCategories() {
        var nav = make({ gridIndex: 2 })
        nav.handleArrow(key(Qt.Key_Right, Qt.AltModifier))
        compare(pageSpy.signalArguments[0][0], 1)
        compare(cursorSpy.count, 0)
    }

    // Right to left, Alt+Left is the next category, as Left is the next cell
    // (review 2026-12-13, F24-GLM).
    function test_altPagesInReadingOrder() {
        var nav = make({ gridIndex: 2, mirrored: true })
        nav.handleArrow(key(Qt.Key_Left, Qt.AltModifier))
        compare(pageSpy.signalArguments[0][0], 1)
    }

    function test_selectionExtendsOnlyWhenActive() {
        var nav = make({ gridIndex: 2 })
        nav.handleArrow(key(Qt.Key_Right, Qt.ShiftModifier))
        compare(extended.length, 0, "multi-selection off: a plain move")
        compare(cursorSpy.count, 1)
        nav.selectionActive = true
        nav.handleArrow(key(Qt.Key_Right, Qt.ShiftModifier))
        compare(extended.length, 1, "through the selection")
        compare(cursorSpy.count, 2)
        nav.gridIndex = -1
        nav.handleArrow(key(Qt.Key_Down, Qt.ShiftModifier))
        compare(extended.length, 1, "the first landing doesn't extend")
    }

    // Typing from a focused grid: control characters (Backspace, Delete) and
    // Ctrl/Alt are not text; Shift and keypad digits are.
    TextInput { id: fieldStub }

    function test_forwardTyping_data() {
        return [
            { tag: "letter", text: "f", mods: 0, out: "f" },
            { tag: "shifted", text: "F", mods: Qt.ShiftModifier, out: "F" },
            { tag: "keypad digit", text: "5", mods: Qt.KeypadModifier, out: "5" },
            { tag: "backspace", text: "\b", mods: 0, out: "" },
            { tag: "delete", text: "\x7f", mods: 0, out: "" },
            { tag: "ctrl", text: "a", mods: Qt.ControlModifier, out: "" },
        ]
    }

    function test_forwardTyping(data) {
        fieldStub.text = ""
        var nav = make({ searchField: fieldStub })
        var ev = { key: 0, text: data.text, modifiers: data.mods, accepted: false }
        compare(nav.forwardTyping(ev), data.out.length > 0)
        compare(fieldStub.text, data.out)
    }

    // Typed text goes in at the field's caret, not at the end.
    function test_forwardTypingInsertsAtTheCaret() {
        fieldStub.text = "kte"
        fieldStub.cursorPosition = 1
        var nav = make({ searchField: fieldStub })
        nav.forwardTyping({ key: 0, text: "a", modifiers: 0, accepted: false })
        compare(fieldStub.text, "kate")
        compare(fieldStub.cursorPosition, 2)
    }

    // The other keys, one handler for both grids (review 2026-12-15,
    // F14-SO): the menu key opens the current item's menu, Space toggles
    // its selection, a letter goes to the search field.
    function test_handleKey() {
        fieldStub.text = ""
        selectionStub.toggled = []
        var nav = make({ gridIndex: 3, searchField: fieldStub, selectionActive: true })
        var menus = 0
        var openMenu = () => { ++menus; return true }

        var e = key(Qt.Key_Menu)
        verify(!nav.handleKey(e, openMenu))
        verify(e.accepted)
        compare(menus, 1)
        nav.handleKey(key(Qt.Key_F10, Qt.ShiftModifier), openMenu)
        compare(menus, 2, "Shift+F10 too")

        var space = { key: Qt.Key_Space, text: " ", modifiers: 0, accepted: false }
        verify(!nav.handleKey(space, openMenu))
        verify(space.accepted)
        compare(selectionStub.toggled, ["cell 3"])
        nav.recentIndex = 1
        nav.handleKey({ key: Qt.Key_Space, text: " ", modifiers: 0, accepted: false }, openMenu)
        compare(selectionStub.toggled, ["cell 3", "recent 1"])
        compare(fieldStub.text, "", "no space typed")

        verify(nav.handleKey({ key: Qt.Key_K, text: "k", modifiers: 0, accepted: false }, openMenu),
               "a letter goes to the search field")
        compare(fieldStub.text, "k")
        verify(!nav.handleKey(key(Qt.Key_End), openMenu))
        compare(cursorSpy.signalArguments[0][1], 9, "the jump keys still jump")
    }
}
