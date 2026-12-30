/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The folder header: shown inside a folder only, it names the folder and
    its Back button goes up a level, and a drag of the launcher's own that
    dwells on it goes up too - out of a favourites folder or a menu group.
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

    // The launcher's own drag (DragSource): a dragged item whose
    // Drag.source is the drag source itself.
    Item {
        id: dragged
        width: 10
        height: 10
        Drag.dragType: Drag.Internal
        Drag.source: dragged
        Drag.hotSpot: Qt.point(5, 5)
    }
    QtObject {
        id: ownDrags
        property var draggedStorageIds: ["org.kde.kate.desktop"]
        function isOwnDrag(drag) { return drag && drag.source === dragged }
    }

    // A drag that dwells on the header goes up a level, to be dropped
    // anywhere there; a group of the menu (not editable) gives nothing up
    // on the way, a favourites folder lets the app go. A quick pass does
    // nothing.
    function test_aDragDwellingOnItGoesUp_data() {
        return [{ tag: "menu group", editable: false }, { tag: "favourites folder", editable: true }]
    }
    function test_aDragDwellingOnItGoesUp(data) {
        const c = Qt.createComponent("../../package/contents/ui/widgets/DrillBar.qml")
        const bar = createTemporaryObject(c, stage, { model: folders, width: 400, dragSource: ownDrags, editable: data.editable })
        const removed = []
        bar.removeMemberRequested.connect(sid => removed.push(sid))
        folders.backs = 0
        dragged.parent = stage
        dragged.x = 500
        dragged.y = 500
        dragged.Drag.active = true
        // A quick pass.
        dragged.x = 100
        dragged.y = bar.height / 2
        tryVerify(() => bar._springArmed, 1000, "over the header")
        dragged.x = 500
        wait(bar.springDwellMs + 100)
        compare(folders.backs, 0, "a quick pass goes nowhere")
        // A dwell.
        dragged.x = 100
        tryCompare(folders, "backs", 1, bar.springDwellMs + 1000, "up a level")
        compare(removed, data.editable ? ["org.kde.kate.desktop"] : [], "the folder lets it go; the menu's group keeps it")
        dragged.Drag.active = false
        dragged.parent = testCase
    }

    // Held on, it goes up a level a dwell, as deep as the folder is.
    function test_heldOnItGoesUpEveryLevel() {
        const c = Qt.createComponent("../../package/contents/ui/widgets/DrillBar.qml")
        const bar = createTemporaryObject(c, stage, { model: folders, width: 400, dragSource: ownDrags })
        folders.backs = 0
        dragged.parent = stage
        dragged.x = 100
        dragged.y = bar.height / 2
        dragged.Drag.active = true
        tryCompare(folders, "backs", 2, 3 * bar.springDwellMs + 1000, "two levels, held")
        dragged.Drag.active = false
        dragged.parent = testCase
    }

    // A file from another program is not the header's: not taken, so its
    // drop does not vanish there.
    Item {
        id: foreign
        width: 10
        height: 10
        Drag.dragType: Drag.Internal
        Drag.source: foreign
        Drag.hotSpot: Qt.point(5, 5)
    }
    function test_aForeignDragIsNotTaken() {
        const c = Qt.createComponent("../../package/contents/ui/widgets/DrillBar.qml")
        const bar = createTemporaryObject(c, stage, { model: folders, width: 400, dragSource: ownDrags })
        foreign.parent = stage
        foreign.x = 100
        foreign.y = bar.height / 2
        foreign.Drag.active = true
        wait(50)
        verify(!foreign.Drag.target, "no target for it")
        verify(!bar._springArmed)
        foreign.Drag.active = false
        foreign.parent = testCase
    }
}
