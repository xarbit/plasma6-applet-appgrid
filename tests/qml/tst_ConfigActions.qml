/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The Actions page: one list for the built-in actions and the
    user's own, moved by keyboard and switched on and off; how many have a
    button; the preview, which is the launcher's own strip and runs
    nothing.
*/

import QtQuick
import QtQuick.Controls
import QtTest
import "config_ranges.js" as ConfigRanges
import "stubs"

import "../../package/contents/ui/config"

TestCase {
    id: testCase
    name: "ConfigActions"
    when: windowShown
    width: 700
    height: 900

    ConfigStub {
        id: configStub
        gridColumns: 5
        iconSize: 2
    }
    function cleanup() { configStub.restore() }

    Component {
        id: pageComponent
        ConfigActionsContent { configuration: configStub; ranges: ConfigRanges.ranges; width: 680; height: 900 }
    }

    function record(id) {
        return { id: id, label: "Mine", icon: "view-refresh", command: "true", runInTerminal: false, placement: "bar" }
    }
    function make() {
        const page = createTemporaryObject(pageComponent, testCase.parent)
        verify(page)
        // The rows are made as the list lays out.
        const list = findChild(page, "actionsList")
        tryVerify(() => list.count > 0 && list.itemAtIndex(list.count - 1) !== null)
        return page
    }
    function rowsOf(page) {
        const list = findChild(page, "actionsList")
        const out = []
        for (let i = 0; i < list.count; ++i)
            out.push(list.itemAtIndex(i).key)
        return out
    }

    // Opening the page changes nothing, a 1.9 list included.
    function test_openedItStoresNothing() {
        const old = ["lock:menu", "sleep:bar"]
        configStub.headerActions = old
        const page = make()
        wait(0)
        // Not with `old`: the setting holds that very array.
        compare(configStub.headerActions, ["lock:menu", "sleep:bar"])
        verify(configStub.headerButtonsAuto)
        verify(findChild(page, "headerButtonsAuto").checked, "as many as fit, the default for a 1.9 list too")
        compare(findChild(page, "headerButtonsMax").value, findChild(page, "previewStrip").barItems.length)
    }

    // The first change stores this version's list, with nothing lost.
    function test_a19ListIsStoredAnew() {
        configStub.headerActions = ["lock:menu", "sleep:bar", "settings:off"]
        configStub.customHeaderActions = [record("custom-1")]
        const page = make()
        mouseClick(findChild(page, "on_settings"))
        verify(configStub.headerActions.every(t => !/:(bar|menu)$/.test(t)))
        compare(configStub.headerActions.length, 11)
        verify(configStub.headerActions.indexOf("settings") >= 0)
        verify(configStub.headerActions.indexOf("custom-1") < configStub.headerActions.indexOf("lock"), "the bar's before the menu's")
        compare(configStub.customHeaderActions.length, 1)
        compare(configStub.headerButtonsAuto, true)
    }

    // Down on the handle: a place on, the focus stays, and again.
    function test_movedByKeyboard() {
        configStub.headerActions = ["sleep", "lock", "restart"]
        configStub.customHeaderActions = [record("custom-1")]
        const page = make()
        compare(rowsOf(page).slice(0, 3), ["sleep", "lock", "restart"])
        const grip = findChild(page, "grip_sleep")
        grip.forceActiveFocus(Qt.TabFocusReason)
        keyClick(Qt.Key_Down)
        compare(configStub.headerActions.slice(0, 3), ["lock", "sleep", "restart"])
        verify(grip.activeFocus, "still the same row")
        keyClick(Qt.Key_Down)
        compare(configStub.headerActions.slice(0, 3), ["lock", "restart", "sleep"])
        wait(0)
        verify(grip.activeFocus, "after the settings were read again too")
        // The view follows the model at its next layout.
        tryVerify(() => rowsOf(page).slice(0, 3).join() === "lock,restart,sleep")
        // The user's own goes up among the built-in ones.
        const own = findChild(page, "grip_custom-1")
        own.forceActiveFocus(Qt.TabFocusReason)
        keyClick(Qt.Key_Up)
        compare(configStub.headerActions[configStub.headerActions.length - 2], "custom-1")
        compare(configStub.customHeaderActions.length, 1)
    }

    function test_draggedByTheHandle() {
        configStub.headerActions = ["sleep", "lock", "restart"]
        const page = make()
        const grip = findChild(page, "grip_sleep")
        const step = findChild(page, "actionsList").itemAtIndex(0).height
        // In the page: the handle moves with what it drags.
        const at = grip.mapToItem(page, 5, 5)
        mousePress(page, at.x, at.y)
        for (let y = 0; y <= step * 1.6; y += 4)
            mouseMove(page, at.x, at.y + y)
        compare(configStub.headerActions[0], "sleep", "stored once it is let go")
        mouseRelease(page, at.x, at.y + step * 1.6)
        compare(configStub.headerActions[0], "lock")
    }

    function test_switchedOff() {
        configStub.headerActions = ["sleep", "settings", "lock"]
        const page = make()
        const box = findChild(page, "on_settings")
        verify(box.checked)
        mouseClick(box)
        compare(configStub.headerActions.slice(0, 3), ["sleep", "settings:off", "lock"])
        verify(!box.checked)
    }

    // The number starts at what shows, and rules the preview.
    function test_howManyByHand() {
        configStub.customHeaderActions = [1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12].map(n => record("custom-" + n))
        const page = make()
        const strip = findChild(page, "previewStrip")
        const spin = findChild(page, "headerButtonsMax")
        const auto = findChild(page, "headerButtonsAuto")
        verify(auto.checked && !spin.enabled)
        const fits = strip.barItems.length
        verify(fits > 0 && strip.menuItems.length > 0, "some fit, some do not: " + fits)
        compare(spin.value, fits)
        mouseClick(auto)
        compare(configStub.headerButtonsAuto, false)
        compare(configStub.headerButtonsMax, fits)
        spin.increase()
        spin.valueModified()
        compare(configStub.headerButtonsMax, fits + 1)
        compare(strip.barItems.length, fits + 1)
        // The line under the last one in the header.
        verify(findChild(page, "line_" + strip.barItems[fits].id).visible)
        // A wider launcher has more.
        mouseClick(auto)
        configStub.gridColumns = 9
        verify(strip.barItems.length > fits)
    }

    // More buttons than fit, by hand and with labels: the preview is as wide
    // as the header they make, not cut off at the grid's width (#200).
    function test_aWideHeaderIsNotCutOff() {
        configStub.customHeaderActions = [1, 2, 3, 4, 5, 6].map(n => record("custom-" + n))
        configStub.showActionLabels = true
        configStub.headerButtonsAuto = false
        configStub.headerButtonsMax = 6
        configStub.gridColumns = 3
        const page = make()
        const strip = findChild(page, "previewStrip")
        const frame = findChild(page, "previewFrame")
        tryVerify(() => strip.barItems.length === 6)
        const right = strip.mapToItem(frame, strip.width, 0).x
        verify(right <= frame.width, "the strip ends at " + right + " in a frame " + frame.width + " wide")
        configStub.showActionLabels = false
        configStub.headerButtonsAuto = true
        configStub.gridColumns = 5
    }

    // In a bar of their own more of them fit, and what does not goes into
    // the menu, by hand too; switched off, the page says so.
    function test_theBarTheyStandIn() {
        configStub.showActionLabels = true
        // Actions of the user's: which session actions there are differs - in
        // the CI's container there is none.
        configStub.customHeaderActions = [1, 2, 3, 4, 5].map(n => record("custom-" + n))
        const page = make()
        const strips = () => ["previewStrip", "previewOwnStrip"].map(name => findChild(page, name)).filter(strip => strip.visible)
        compare(strips().length, 1)
        const beside = strips()[0].barItems.length
        verify(findChild(page, "previewField").visible)
        configStub.actionsBesideSearch = false
        compare(strips().length, 1)
        verify(strips()[0].ownBar && strips()[0].barItems.length > beside)
        verify(!findChild(page, "previewField").visible)
        configStub.customHeaderActions = [1, 2, 3, 4, 5, 6, 7, 8, 9].map(n => record("custom-" + n))
        configStub.headerButtonsAuto = false
        configStub.headerButtonsMax = 20
        tryVerify(() => strips()[0].menuItems.length > 0, 1000, "not past the edge")
        const note = findChild(page, "actionsOffNote")
        verify(!note.visible)
        configStub.showActions = false
        verify(note.visible)
        verify(!findChild(page, "launcherActions").enabled)
        compare(strips().length, 0)
        verify(findChild(page, "previewField").visible, "the search field alone")
    }

    // Only a bar of their own has an alignment.
    function test_theAlignment() {
        const page = make()
        const box = findChild(page, "actionsAlignment")
        verify(!box.visible, "beside the search field there is none")
        configStub.actionsBesideSearch = false
        configStub.headerActions = ["settings", "sleep:off", "restart:off", "shutdown:off", "lock:off", "logout:off", "switchuser:off", "hibernate:off", "pin:off"]
        tryVerify(() => box.visible)
        const strip = findChild(page, "previewOwnStrip")
        const button = () => strip._keyButtons()[0]
        waitForRendering(page, 200)
        const gaps = () => [Math.round(button().x), Math.round(strip.width - button().x - button().width)]
        tryVerify(() => gaps()[0] === 0 && gaps()[1] > 100, 1000, "left")
        findChild(page, "actionsAlignment2").clicked()
        compare(configStub.actionsAlignment, 2)
        tryVerify(() => gaps()[1] === 0 && gaps()[0] > 100, 1000, "right")
        findChild(page, "actionsAlignment1").clicked()
        tryVerify(() => Math.abs(gaps()[0] - gaps()[1]) <= 1 && gaps()[0] > 50, 1000, "center")
        verify(findChild(page, "actionsAlignment1").checked && !findChild(page, "actionsAlignment2").checked)
        // Right to left, left is still the left of the screen.
        strip.LayoutMirroring.enabled = true
        configStub.actionsAlignment = 0
        tryVerify(() => gaps()[0] === 0 && gaps()[1] > 100, 1000, "left, mirrored")
    }

    function test_addChangeRemove() {
        const page = make()
        const dialog = findChild(page, "actionDialog")
        const list = findChild(page, "launcherActions")
        list._add()
        tryCompare(dialog, "opened", true)
        const ok = dialog.standardButton(0x400 /* Ok */)
        verify(!ok.enabled, "no command yet")
        findChild(dialog.contentItem, "actionName").text = "  Mine "
        findChild(dialog.contentItem, "actionCommand").text = "true"
        verify(ok.enabled)
        dialog.accept()
        compare(configStub.customHeaderActions.length, 1)
        compare(configStub.customHeaderActions[0].label, "Mine")
        compare(configStub.headerActions[configStub.headerActions.length - 1], "custom-1")
        tryVerify(() => findChild(page, "edit_custom-1") !== null)
        findChild(page, "edit_custom-1").clicked()
        tryCompare(dialog, "opened", true)
        compare(findChild(dialog.contentItem, "actionName").text, "Mine")
        findChild(dialog.contentItem, "actionCommand").text = "false"
        dialog.accept()
        compare(configStub.customHeaderActions[0].command, "false")
        findChild(page, "remove_custom-1").clicked()
        compare(configStub.customHeaderActions.length, 0)
        verify(configStub.headerActions.indexOf("custom-1") < 0)
    }

    // The preview is the launcher's strip, with nothing behind its buttons:
    // no focus, no click - one of them shuts the computer down.
    function test_thePreviewRunsNothing() {
        configStub.headerActions = ["settings"]
        const strip = findChild(make(), "previewStrip")
        compare(strip.barItems[0].id, "settings")
        const button = strip._keyButtons()[0]
        const triggered = []
        strip.actionTriggered.connect(() => triggered.push("ran"))
        strip.configureRequested.connect(() => triggered.push("settings"))
        mouseClick(button)
        button.click()
        compare(triggered, [])
        compare(button.focusPolicy, Qt.NoFocus)
    }

    // The user's own words in a tooltip are no markup.
    function test_aNameIsNoMarkup() {
        configStub.customHeaderActions = [Object.assign(record("custom-1"), { label: "<b>Q&A</b>" })]
        const page = make()
        const button = findChild(page, "edit_custom-1")
        verify(!button.text.includes("<b>"), button.text)
        verify(!button.ToolTip.text.includes("<b>"), button.ToolTip.text)
        verify(button.label.includes("<b>Q&A</b>"), "a screen reader's is as it was typed")
    }

    // Beside each other as a group of radio buttons.
    function test_theAlignmentByKeyboard() {
        configStub.actionsBesideSearch = false
        const page = make()
        const left = findChild(page, "actionsAlignment0")
        tryVerify(() => left.visible)
        left.forceActiveFocus(Qt.TabFocusReason)
        keyClick(Qt.Key_Right)
        compare(configStub.actionsAlignment, 1)
        verify(findChild(page, "actionsAlignment1").activeFocus)
        verify(findChild(page, "actionsAlignment1").checked && !left.checked)
        keyClick(Qt.Key_Left)
        keyClick(Qt.Key_Left)
        compare(configStub.actionsAlignment, 0, "none before the first")
    }

    // The bar's room is kept however the buttons stand in it, with one
    // apart in the middle too.
    function test_theOwnBarKeepsToItsRoom_data() {
        return [{ tag: "the pin at the right", positions: ["pin:right"], order: [] },
                { tag: "one in the middle", positions: ["pin:right", "custom-1:center"], order: ["custom-1", "pin"] }]
    }
    function test_theOwnBarKeepsToItsRoom(data) {
        configStub.headerActionPositions = data.positions
        // The one in the middle first, so it has a button.
        configStub.headerActions = data.order
        configStub.actionsBesideSearch = false
        configStub.showActionLabels = true
        configStub.customHeaderActions = [1, 2, 3, 4, 5, 6, 7, 8, 9].map(n => record("custom-" + n))
        const page = make()
        const strip = findChild(page, "previewOwnStrip")
        for (const alignment of [0, 1, 2]) {
            configStub.actionsAlignment = alignment
            for (let columns = 3; columns <= 10; ++columns) {
                configStub.gridColumns = columns
                tryVerify(() => strip.implicitWidth <= strip.room + 0.5, 1000, alignment + ", " + columns + ": " + strip.implicitWidth + " of " + strip.room)
            }
        }
    }

    // In a bar of their own each action has its place: with the others
    // ("—"), or apart at the left, in the middle, at the right - the pin at
    // the right to start with. Beside the search field they stand together,
    // and there is none.
    function test_eachActionsPlace() {
        configStub.actionsBesideSearch = false
        const page = make()
        const box = findChild(page, "position_pin")
        verify(box.visible)
        compare(box.currentValue, "right")
        compare(findChild(page, "position_lock").currentValue, "")
        compare(findChild(page, "position_lock").currentText, "—")
        const lock = findChild(page, "position_lock")
        lock.currentIndex = 1
        lock.activated(1)
        tryVerify(() => configStub.headerActionPositions.indexOf("lock:left") >= 0)
        verify(configStub.headerActionPositions.indexOf("pin:right") >= 0, "the pin's kept")
        configStub.actionsBesideSearch = true
        tryVerify(() => !findChild(page, "position_pin").visible)
    }

    // The pin apart at the right always has its button: the number of
    // buttons and the line where the menu starts are the others'.
    function test_oneApartIsNotCounted() {
        configStub.actionsBesideSearch = false
        configStub.showActionLabels = true
        configStub.customHeaderActions = [1, 2, 3, 4, 5, 6, 7, 8, 9].map(n => record("custom-" + n))
        const page = make()
        const strip = findChild(page, "previewOwnStrip")
        tryVerify(() => strip.menuItems.length > 0, 1000, "some go into the menu")
        verify(strip.barItems.some(r => r.id === "pin"))
        const preview = findChild(page, "actionsPreview") ?? page.preview
        compare(preview.count, strip.barItems.filter(r => r.id !== "pin").length)
        verify(preview.lastWithButton !== "pin", "the line under the last counted one: " + preview.lastWithButton)
    }
}
