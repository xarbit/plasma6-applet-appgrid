/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The By Category view: a category picked in the bar moves its cursor (so
    Down from the search field lands on that category), but Enter launches
    only from a cursor that is shown - the grid holding focus, as in the All
    grid (review 2026-12-13, F1-02).
*/

import QtQuick
import QtTest
import "../../package/contents/ui/controllers"

TestCase {
    id: testCase
    name: "CategoryGridView"
    when: windowShown
    width: 400
    height: 400

    GridHost { id: host }
    // The search field, which keeps focus after a pick in the bar.
    TextInput { id: field }

    QtObject {
        id: rows
        function rowForCategory(name) { return name === "Games" ? 0 : -1 }
        function flatIndexOfCategory(name) { return name === "Games" ? 0 : -1 }
        property int appCount: 3
        property bool active: false
        property int columns: 0
        signal sectionsChanged()
        function proxyIndexAt(i) { return 40 + i }
    }

    SignalSpy { id: launched; target: host; signalName: "launchAppRequested" }

    function test_aBarPickLaunchesNothingUntilTheGridHasFocus() {
        const c = Qt.createComponent("../../package/contents/ui/views/CategoryGridView.qml")
        verify(c.status === Component.Ready, c.errorString())
        const v = createTemporaryObject(c, testCase, { host: host, rowsModel: rows, model: 0, width: 400, height: 400 })
        verify(v)
        launched.clear()
        field.forceActiveFocus()
        v.scrollToCategory("Games")
        compare(v.appIndex, 0, "the cursor is on the category, for Down")
        v.activateCurrent()
        compare(launched.count, 0, "an unseen cursor launches nothing")
        v.forceActiveFocus()
        v.activateCurrent()
        compare(launched.count, 1)
        compare(launched.signalArguments[0][0], 40)
    }

    // A list with a name for a screen reader (review 2026-12-13, Z10-DS).
    function test_theViewIsANamedList() {
        const c = Qt.createComponent("../../package/contents/ui/views/CategoryGridView.qml")
        const v = createTemporaryObject(c, testCase, { host: host, rowsModel: rows, model: 0 })
        compare(v.Accessible.role, Accessible.List)
        verify(v.Accessible.name.length > 0)
    }
}
