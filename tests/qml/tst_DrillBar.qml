/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The folder header: shown inside a folder only, it names the folder and
    its Back button goes up a level (review 2026-12-14 second round,
    F30-DS: it had no test).
*/

import QtQuick
import QtQuick.Window
import QtTest

TestCase {
    id: testCase
    name: "DrillBar"
    width: 400
    height: 100
    when: windowShown

    Window {
        width: 400
        height: 100
        visible: true
        Item {
            id: stage
            anchors.fill: parent
        }
    }

    QtObject {
        id: folders
        property bool canGoBack: true
        property string currentFolderName: "Office & Co"
        property string currentPath: "office"
        property int backs: 0
        function goBack() { backs++ }
    }

    function test_insideAFolderItNamesItAndGoesBack() {
        const c = Qt.createComponent("../../package/contents/ui/widgets/DrillBar.qml")
        verify(c.status === Component.Ready, c.errorString())
        const bar = createTemporaryObject(c, stage, { model: folders, width: 400 })
        verify(bar.visible)
        folders.backs = 0
        const button = findChild(bar, "drillBack")
        verify(button)
        mouseClick(button)
        compare(folders.backs, 1)
        compare(findChild(bar, "drillName").text, "Office & Co")
        folders.canGoBack = false
        verify(!bar.visible, "at the top level it hides")
        compare(bar.implicitHeight, 0)
        folders.canGoBack = true
    }
}
