/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The header actions take the keyboard: focusFirst() (Shift+Tab from the
    search field) lands on the first button, Tab / arrows walk them, and
    Escape or Tab past the end hand focus back (review 2026-12-13, F1-03).
*/

import QtQuick
import QtTest
import org.kde.kirigami as Kirigami
import org.kde.plasma.components as PlasmaComponents

TestCase {
    id: testCase
    name: "ActionStrip"
    when: windowShown
    width: 400
    height: 100

    // SessionControl's surface: what can run, and what ran.
    QtObject {
        id: session
        property var availability: ({ "sleep": false, "hibernate": false, "restart": false, "shutdown": false,
                                      "lock": true, "logout": false, "switchuser": false })
        property var ran: []
        function run(id) { ran = ran.concat([id]); return true }
    }

    SignalSpy { id: leaveSpy; signalName: "leaveRequested" }

    // Right to left, as GridPanel mirrors its children.
    Component {
        id: mirroredParent
        Item {
            width: 400
            height: 100
            LayoutMirroring.enabled: true
            LayoutMirroring.childrenInherit: true
        }
    }

    function make(parentItem) {
        const c = Qt.createComponent("../../package/contents/ui/widgets/ActionStrip.qml")
        verify(c.status === Component.Ready, c.errorString())
        const s = createTemporaryObject(c, parentItem || testCase.parent, {
            showActionLabels: false, headerActions: ["lock", "settings"], buttonsAuto: false, buttonsMax: 9,
            updateChecker: null, sessionActions: session
        })
        verify(s)
        leaveSpy.target = s
        leaveSpy.clear()
        return s
    }

    function focused(s) {
        const buttons = s._keyButtons()
        for (let i = 0; i < buttons.length; ++i)
            if (buttons[i].activeFocus)
                return i
        return -1
    }

    function test_theKeyboardWalksTheButtons() {
        const s = make()
        compare(s._keyButtons().length, 2)
        verify(s.focusFirst())
        compare(focused(s), 0)
        keyClick(Qt.Key_Tab)
        compare(focused(s), 1)
        keyClick(Qt.Key_Left)
        compare(focused(s), 0)
        keyClick(Qt.Key_Backtab)
        compare(leaveSpy.count, 1, "past the start: back to the field")
        verify(s.focusFirst())
        keyClick(Qt.Key_Escape)
        compare(leaveSpy.count, 2)
    }

    // Right to left the buttons run from the right: Left goes to the next
    // one, Right back; Tab keeps the focus order. The arrows went by screen
    // order the other way round (review 2026-12-15, F22-SO).
    function test_theArrowsFollowTheReadingDirection() {
        const s = make(createTemporaryObject(mirroredParent, testCase.parent))
        verify(s.focusFirst())
        keyClick(Qt.Key_Left)
        compare(focused(s), 1, "left is forward right to left")
        keyClick(Qt.Key_Right)
        compare(focused(s), 0)
        keyClick(Qt.Key_Tab)
        compare(focused(s), 1, "Tab stays forward")
    }

    // The panel's Escape asks whether a header button has the focus, to go
    // back to the field rather than close. The strip's own activeFocus never
    // says so (a RowLayout is no FocusScope): hasKeyFocus does (review
    // 2026-12-14, F11-DS).
    function test_theStripKnowsItHasTheFocus() {
        const s = make()
        verify(!s.hasKeyFocus)
        verify(s.focusFirst())
        verify(s.hasKeyFocus, "a header button has the focus")
        verify(!s.activeFocus, "the RowLayout itself never does")
    }

    // A session action runs through SessionControl, by its id, and shows by
    // what it reports; the header's own actions never go there.
    function test_sessionActionsGoThroughTheSessionControl() {
        const s = make()
        session.ran = []
        compare(s._availability["lock"], true)
        compare(s._availability["sleep"], false)
        s._run("lock")
        compare(session.ran, ["lock"])
        s._run("settings")
        compare(session.ran, ["lock"])
    }

    // The user's own command starts a program: closed as after a launch
    // (#237); a session action or the settings close plainly (review
    // 2026-12-22, F11).
    SignalSpy { id: launchSpy; signalName: "launchTriggered" }
    SignalSpy { id: actionSpy; signalName: "actionTriggered" }
    function test_aCommandClosesAsALaunch() {
        const s = make()
        const ran = []
        s.commandRunner = { runCommand: (c, sh) => ran.push(c), runInTerminal: (c, sh) => ran.push("t " + c) }
        launchSpy.target = s
        launchSpy.clear()
        actionSpy.target = s
        actionSpy.clear()
        s._runCustom({ command: "kate", runInTerminal: false })
        s._runCustom({ command: "htop", runInTerminal: true })
        compare(ran, ["kate", "t htop"])
        compare(launchSpy.count, 2)
        compare(actionSpy.count, 0)
        s._run("lock")
        compare(actionSpy.count, 1)
        compare(launchSpy.count, 2)
    }

    // As many as fit in the room, the rest in the menu, in order; the
    // user's own among them.
    function test_theRestGoesIntoTheMenu() {
        const s = make()
        s.customHeaderActions = [{ id: "custom-1", label: "Mine", icon: "system-run", command: "true", runInTerminal: false, placement: "bar" }]
        s.headerActions = ["custom-1", "lock", "settings"]
        s.buttonsAuto = true
        s.room = 10000
        compare(s.barItems.map(r => r.id), ["custom-1", "lock", "settings"])
        compare(s._keyButtons().length, 3, "no menu button")
        const one = s._keyButtons()[0].width
        s.room = one * 2 + s.spacing + 1
        compare(s.barItems.map(r => r.id), ["custom-1"])
        compare(s.menuEntries.map(e => e.text), ["Lock", "Settings"])
        compare(s._keyButtons().length, 2, "one, and the menu button")
        verify(s.implicitWidth <= s.room + 0.5, "it keeps to its room")
        s.room = 0
        compare(s.barItems.length, 0)
        // Labels need more room.
        s.room = 3 * one + 2 * s.spacing + 1
        compare(s.barItems.length, 3)
        s.showActionLabels = true
        tryVerify(() => s.barItems.length < 3)
    }

    // Another button of the same number, wider: measured anew.
    function test_theCountFollowsTheButtonsWidth() {
        const s = make()
        const own = label => [{ id: "custom-1", label: label, icon: "system-run", command: "true", runInTerminal: false, placement: "bar" }]
        s.showActionLabels = true
        s.headerActions = ["custom-1", "lock", "settings"]
        s.customHeaderActions = own("A")
        s.buttonsAuto = true
        s.room = 10000
        wait(0)
        s.room = s.implicitWidth + 1
        compare(s.barItems.length, 3)
        s.customHeaderActions = own("A label that is a good deal longer")
        tryVerify(() => s.barItems.length < 3)
        s.customHeaderActions = own("A")
        tryCompare(s.barItems, "length", 3)
    }

    // The buttons' margins are the strip's own, whatever the Plasma theme
    // gives: the launcher and the preview count the same.
    function test_theMarginsAreItsOwn() {
        const s = make()
        for (const button of s._keyButtons()) {
            for (const side of ["topPadding", "leftPadding", "rightPadding", "bottomPadding"])
                compare(button[side], Kirigami.Units.smallSpacing, side)
        }
    }

    // A label of the user's own shows as typed, on the button and in its
    // tooltip: no markup (review 2026-12-21, Z1).
    function test_aCustomLabelIsNoMarkup() {
        const s = make()
        s.customHeaderActions = [{ id: "custom-1", label: "<b>Q&A</b>", icon: "system-run", command: "true",
                                   runInTerminal: false, placement: "bar" }]
        compare(s._keyButtons().length, 3)
        const button = s._keyButtons()[2]
        compare(button.Accessible.name, "<b>Q&A</b>")
        verify(!button.PlasmaComponents.ToolTip.text.includes("<b>"))
        verify(button.PlasmaComponents.ToolTip.text.includes("&lt;b&gt;Q&amp;A"))
        s.showActionLabels = true
        verify(button.text.length > 0)
        verify(!button.text.includes("<b>"))
    }

    // An "&" in the user's own label is a character, not a mnemonic marker:
    // "Q&A" showed as "QA" (review 2026-12-22, F2D2).
    function test_anAmpersandIsShownAsTyped() {
        const s = make()
        s.customHeaderActions = [{ id: "custom-1", label: "Q&A", icon: "system-run", command: "true",
                                   runInTerminal: false, placement: "bar" }]
        s.showActionLabels = true
        const button = s._keyButtons()[2]
        compare(button.Kirigami.MnemonicData.richTextLabel, "Q&A")
        compare(button.Accessible.name, "Q&A")
    }
}
