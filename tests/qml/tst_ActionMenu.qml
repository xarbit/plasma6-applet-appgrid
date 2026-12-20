/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Coverage for ActionMenu.qml (#209): the native menu shows the entries it
    is opened with, submenus included, and a chosen row comes back as its id
    and arg; the same key again right as it closed leaves it closed.
*/

import QtQuick
import QtTest

import "../../package/contents/ui/widgets"

TestCase {
    id: testCase
    name: "ActionMenu"
    width: 300
    height: 300
    when: windowShown

    Item { id: anchor; width: 300; height: 300 }

    Component {
        id: menuComponent
        ActionMenu { anchorItem: anchor; anchorPoint: Qt.point(10, 10) }
    }

    SignalSpy { id: triggeredSpy; signalName: "triggered" }

    readonly property var entries: [
        { id: "a", text: "A", icon: "", enabled: true, arg: null },
        { type: "separator" },
        { type: "section", text: "Heading" },
        { text: "More", icon: "", subActions: [{ id: "b", text: "B", icon: "", enabled: true, arg: 7 }] }
    ]

    function rowsOf(menu) {
        return findChild(menu, "rows")
    }

    function test_rowsAndTrigger() {
        const menu = createTemporaryObject(menuComponent, testCase)
        triggeredSpy.target = menu
        triggeredSpy.clear()
        menu.popup(entries, "k")
        tryVerify(() => menu.opened)
        const rows = rowsOf(menu)
        compare(rows.count, 4)
        verify(rows.objectAt(1).separator)
        // A heading: a section with its text, chosen by nothing.
        const heading = rows.objectAt(2)
        verify(heading.section && !heading.separator)
        compare(heading.text, "Heading")
        heading.clicked()
        compare(triggeredSpy.count, 0, "a heading runs nothing")
        const more = rows.objectAt(3)
        verify(more.subMenu, "a submenu row")
        compare(more.subRows.count, 1)

        rows.objectAt(0).clicked()
        compare(triggeredSpy.count, 1)
        compare(triggeredSpy.signalArguments[0][0], "a")
        more.subRows.objectAt(0).clicked()
        compare(triggeredSpy.signalArguments[1][0], "b")
        compare(triggeredSpy.signalArguments[1][1], 7)
        more.clicked()
        compare(triggeredSpy.count, 2, "a submenu row runs nothing")
        menu.close()
    }

    // The click that closed the menu, reaching what opened it, toggles it
    // closed; another key, or a moment later, opens.
    function test_reopenGuard() {
        const menu = createTemporaryObject(menuComponent, testCase)
        menu.popup(entries, "k")
        tryVerify(() => menu.opened)
        menu.close()
        tryVerify(() => !menu.opened)
        menu.popup(entries, "k")
        verify(!menu.opened, "same key, at once: stays closed")
        menu.popup(entries, "other")
        tryVerify(() => menu.opened, 1000, "another key opens")
        menu.close()
        tryVerify(() => !menu.opened)
        tryVerify(() => !menu.reopenGuarded, 2000)
        menu.popup(entries, "other")
        tryVerify(() => menu.opened, 1000, "later, the same key opens")
        menu.close()
    }

    function test_nothingToShow() {
        const menu = createTemporaryObject(menuComponent, testCase)
        menu.popup([], "k")
        wait(50)
        verify(!menu.opened)
    }
}
