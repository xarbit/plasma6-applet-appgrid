/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The folder header: shown inside a folder only, it names the folder and
    its Back button goes up a level, and a drag of the launcher's own that
    dwells on it goes up too - out of a favourites folder or a menu group.
    Every level between the top one and the open folder is a crumb: to go
    to, to hold a drag on, and to drop on.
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
        id: win
        width: 400
        height: 100
        visible: true
        Item {
            id: stage
            anchors.fill: parent
        }
        // The search field, which normally holds the focus.
        TextInput {
            id: field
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

    // The search field holds the focus, in an active window.
    function focusField() {
        win.requestActivate()
        tryVerify(() => win.active)
        field.forceActiveFocus()
        tryVerify(() => field.activeFocus)
    }

    function test_insideAFolderItNamesItAndGoesBack() {
        const c = Qt.createComponent("../../package/contents/ui/widgets/DrillBar.qml")
        verify(c.status === Component.Ready, c.errorString())
        const bar = createTemporaryObject(c, stage, { model: folders, width: 400 })
        verify(bar.visible)
        folders.backs = 0
        const button = findChild(bar, "drillBack")
        verify(button)
        focusField()
        let backsAtClick = -1
        bar.levelClicked.connect(() => backsAtClick = folders.backs)
        mouseClick(button)
        compare(folders.backs, 1)
        compare(backsAtClick, 0, "a pointer's level change, told before it goes")
        verify(field.activeFocus, "a click on Back leaves the search field its focus")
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

    // A menu group three levels down: the whole menu, Games, Arcade,
    // Pinball open.
    QtObject {
        id: deep
        property bool canGoBack: true
        property string currentFolderName: "Pinball"
        property string currentPath: "Games/Arcade/Pinball/"
        property var trail: [{ path: "Games/", name: "Games" }, { path: "Games/Arcade/", name: "Arcade" }]
        property var log: []
        function goBack() { log.push("back") }
        // As the menu does: the crumbs below the level gone to go away.
        function goTo(path) {
            log.push("goTo " + path)
            trail = trail.filter(level => level.path.length < path.length)
        }
        function acceptsApps(path) { return true }
        function moveApps(sids, from, to) { log.push("moveApps " + sids.join(",") + " " + from + " " + to); return true }
        function moveFolderInto(group, into) { log.push("moveFolderInto " + group + " " + into); return true }
    }
    QtObject {
        id: groupDrags
        property var draggedStorageIds: ["org.kde.kate.desktop"]
        property string sourceFolderId: ""
        function isOwnDrag(drag) { return drag && drag.source === dragged }
    }
    function makeDeep(props) {
        deep.log = []
        deep.trail = [{ path: "Games/", name: "Games" }, { path: "Games/Arcade/", name: "Arcade" }]
        const c = Qt.createComponent("../../package/contents/ui/widgets/DrillBar.qml")
        return createTemporaryObject(c, stage, Object.assign({ model: deep, width: 400, dragSource: groupDrags }, props || {}))
    }
    function dragTo(item) {
        const at = item.mapToItem(stage, item.width / 2, item.height / 2)
        dragged.parent = stage
        dragged.x = at.x - 5
        dragged.y = at.y - 5
        dragged.Drag.active = true
    }
    function endDrag() {
        dragged.Drag.active = false
        dragged.parent = testCase
    }

    // Every level between the top one and the open group, named, and a
    // click goes there. The top level is Back's (and the tab's), not a
    // crumb.
    function test_theCrumbsAreTheLevels() {
        const bar = makeDeep()
        compare(findChild(bar, "crumb0").text, "Games")
        compare(findChild(bar, "crumb1").text, "Arcade")
        compare(findChild(bar, "crumb2"), null, "the open group is the name, not a crumb")
        compare(findChild(bar, "drillName").text, "Pinball")
        focusField()
        let logAtClick = null
        bar.levelClicked.connect(() => logAtClick = deep.log.slice())
        mouseClick(findChild(bar, "crumb0"))
        compare(logAtClick, [], "told before it goes")
        verify(field.activeFocus, "nor does a click on a crumb take it")
        compare(deep.log, ["goTo Games/"])
    }

    // Right to left, the row runs the other way, and Back and the arrows
    // between the levels point it, as Kirigami's own.
    function test_rightToLeftTheArrowsTurn() {
        const bar = makeDeep()
        compare(findChild(bar, "drillBack").icon.name, "go-previous-symbolic")
        compare(findChild(bar, "crumbArrow").source, "go-next-symbolic")
        bar.LayoutMirroring.enabled = true
        bar.LayoutMirroring.childrenInherit = true
        compare(findChild(bar, "drillBack").icon.name, "go-previous-symbolic-rtl")
        compare(findChild(bar, "crumbArrow").source, "go-next-symbolic-rtl")
    }

    // A drag held on a crumb goes to that level.
    function test_heldOnACrumbItGoesThere() {
        const bar = makeDeep()
        waitForRendering(bar)
        dragTo(findChild(bar, "crumb0"))
        tryVerify(() => deep.log.indexOf("goTo Games/") >= 0, bar.springDwellMs + 1000, "to that level: " + deep.log)
        endDrag()
    }

    // Dropped on a crumb, with the menu arranged here: moved to that level
    // from where it came from; a group by its path. Not arranged: nothing.
    function test_aDropOnACrumb_data() {
        return [
            { tag: "an app", editable: true, group: "", log: ["moveApps org.kde.kate.desktop Games/Arcade/Pinball/ Games/"] },
            { tag: "a group", editable: true, group: "Games/Arcade/Pinball/Flippers/", log: ["moveFolderInto Games/Arcade/Pinball/Flippers/ Games/"] },
            { tag: "not arranged", editable: false, group: "", log: [] }
        ]
    }
    function test_aDropOnACrumb(data) {
        groupDrags.sourceFolderId = data.group
        const bar = makeDeep({ menuEditable: data.editable, fromPath: "Games/Arcade/Pinball/" })
        waitForRendering(bar)
        dragTo(findChild(bar, "crumb0"))
        dragged.Drag.drop()
        compare(deep.log.filter(entry => !entry.startsWith("goTo") && entry !== "back"), data.log)
        endDrag()
        groupDrags.sourceFolderId = ""
    }

    // Gone to a crumb's level - the crumbs below it gone - then on to a
    // higher one: the latch lets go, and that one's dwell goes there too.
    function test_onFromOneCrumbToAnother() {
        const bar = makeDeep()
        waitForRendering(bar)
        dragTo(findChild(bar, "crumb1"))
        tryVerify(() => deep.log.length > 0, bar.springDwellMs + 1000)
        tryVerify(() => findChild(bar, "crumb1") === null, 1000, "the crumbs below it gone")
        dragTo(findChild(bar, "crumb0"))
        tryVerify(() => deep.log.length > 1, bar.springDwellMs + 1000)
        compare(deep.log, ["goTo Games/Arcade/", "goTo Games/"])
        endDrag()
    }

    // In over the header's bare part, then on to a crumb: only the crumb's
    // dwell runs, and a drop there is the crumb's - not the Back's.
    function test_fromTheHeaderOnToACrumb() {
        const bar = makeDeep({ menuEditable: true, fromPath: "Games/Arcade/Pinball/" })
        waitForRendering(bar)
        dragTo(findChild(bar, "drillName"))
        tryVerify(() => bar._springArmed, 1000, "over the header")
        dragTo(findChild(bar, "crumb0"))
        tryVerify(() => bar._hoverPath === "Games/", 1000, "on the crumb")
        verify(!bar._springArmed, "the Back's dwell gave way")
        dragged.Drag.drop()
        compare(deep.log, ["moveApps org.kde.kate.desktop Games/Arcade/Pinball/ Games/"])
        endDrag()
        // Held there instead: to that level, and not up by Back.
        const held = makeDeep()
        waitForRendering(held)
        dragTo(findChild(held, "drillName"))
        dragTo(findChild(held, "crumb0"))
        tryVerify(() => deep.log.length > 0, held.springDwellMs + 1000)
        // A hand never holds quite still: nudged, it stays at that level.
        dragged.x += 1
        wait(held.springDwellMs + 200)
        dragged.x += 1
        wait(held.springDwellMs + 200)
        compare(deep.log, ["goTo Games/"])
        endDrag()
    }
}
