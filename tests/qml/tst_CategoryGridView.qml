/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The By Category view: Enter launches only from a cursor that is shown -
    the view holding focus - not from one a category pick in the bar moved
    while focus stayed in the search field (port of main 2a471f8).
*/

import QtQuick
import QtTest

TestCase {
    id: testCase
    name: "CategoryGridView"
    when: windowShown
    width: 400
    height: 400

    TextInput { id: field }

    function test_anUnseenCursorLaunchesNothing() {
        const c = Qt.createComponent("../../package/contents/ui/views/CategoryGridView.qml")
        verify(c.status === Component.Ready, c.errorString())
        const v = createTemporaryObject(c, testCase.parent, { hoverAnimation: 0, shadowEnabled: false, width: 400, height: 400 })
        verify(v)
        const launched = createTemporaryQmlObject("import QtTest; SignalSpy { signalName: \"launched\" }", testCase)
        launched.target = v
        v.flatApps = [{ proxyIndex: 7 }]
        v.currentIndex = 0
        field.forceActiveFocus()
        v.activateCurrent()
        compare(launched.count, 0, "focus in the field: nothing launches")
        v.forceActiveFocus()
        v.currentIndex = 0
        v.activateCurrent()
        compare(launched.count, 1)
        compare(launched.signalArguments[0][0], 7)
    }

    // Enter on several selected apps asks before the bulk launch; the
    // selection stays for that confirmation, which can be cancelled (port
    // of main 4155b85f, review 2026-12-27 E2-DS).
    function test_aBulkLaunchKeepsTheSelection() {
        const c = Qt.createComponent("../../package/contents/ui/views/CategoryGridView.qml")
        verify(c.status === Component.Ready, c.errorString())
        const v = createTemporaryObject(c, testCase.parent, { hoverAnimation: 0, shadowEnabled: false, width: 400, height: 400 })
        verify(v)
        const bulk = createTemporaryQmlObject("import QtTest; SignalSpy { signalName: \"bulkLaunchRequested\" }", testCase)
        bulk.target = v
        v.flatApps = [{ proxyIndex: 0, storageId: "a.desktop" }, { proxyIndex: 1, storageId: "b.desktop" }]
        v.toggleSelectionBySid("a.desktop")
        v.toggleSelectionBySid("b.desktop")
        v.forceActiveFocus()
        v.activateCurrent()
        compare(bulk.count, 1)
        compare(v.selectedSidList().sort().join(","), "a.desktop,b.desktop", "kept for the confirmation")
    }

    // Space on a highlighted recent selects it, as on a grid app - it typed a
    // space into the search field (port of main 50796d6).
    function test_spaceOnARecentSelectsIt() {
        const c = Qt.createComponent("../../package/contents/ui/views/CategoryGridView.qml")
        verify(c.status === Component.Ready, c.errorString())
        const apps = { shownRecentApps: ["r.desktop"],
                       getByStorageId: sid => ({ name: "R", iconName: "", genericName: "", comment: "", installSource: "", desktopFile: "" }) }
        const v = createTemporaryObject(c, testCase.parent, { hoverAnimation: 0, shadowEnabled: false, width: 400, height: 400,
                                                             appsModel: apps, showRecents: true, searchField: field })
        v.flatApps = [{ proxyIndex: 0, storageId: "a.desktop" }]
        field.text = ""
        v.forceActiveFocus()
        v.recentIndex = 0
        v.currentIndex = -1
        keyClick(Qt.Key_Space)
        compare(field.text, "", "no space in the search")
        compare(v.selectedSidList(), ["r.desktop"])
    }
}
