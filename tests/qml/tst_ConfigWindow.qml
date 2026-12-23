/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The settings window itself, loaded from the bundle the daemon loads
    (qrc:/qt/qml/appgrid/ConfigWindow.qml), on stubs for what the daemon
    injects: closing it with something not applied asks first - and only
    then -, and every page of the sidebar is the page it names.
*/

import QtQuick
import QtTest
import org.kde.kirigami as Kirigami
import "config_ranges.js" as ConfigRanges

import "stubs"

TestCase {
    id: testCase
    name: "ConfigWindow"
    when: windowShown

    component Settings: ConfigStub {
        property int saved: 0
        function save() { ++saved }
    }
    Settings { id: live }
    Settings { id: buffer }

    QtObject {
        id: controller
        property bool isUniversalBuild: true
        property var launchState: null
        property var menuTreeModel: null
        function categoryList() { return [] }
        property var plasmoidClient: QtObject {
            function hasTargetWidget() { return false }
            property bool targetWidgetIsPanel: false
            property int targetWidgetFormFactor: 0
            property var widgetSettings: null
            signal targetWidgetChanged()
            function requestWidgetSettings() {}
            function setWidgetSettings(values) {}
            function shortcutText(sequence) { return "" }
        }
        property var systemActions: QtObject {
            function systemInfo(variant) { return ({}) }
            function availableShells() { return [] }
            function copyText(text) {}
        }
    }

    function cleanup() {
        live.restore()
        buffer.restore()
    }
    function open() {
        const c = Qt.createComponent("qrc:/qt/qml/appgrid/ConfigWindow.qml")
        verify(c.status === Component.Ready, c.errorString())
        const win = createTemporaryObject(c, null, {
            appGridConfig: live, appGridConfigBuffer: buffer, appGridController: controller,
            aboutData: { displayName: "AppGrid", version: "2", shortDescription: "", copyrightStatement: "", desktopFileName: "",
                         homepage: "", bugAddress: "", licenses: [], authors: [], credits: [] },
            editableKeys: ["showDividers", "iconSize"], widgetKeys: [], configRanges: ConfigRanges.ranges
        })
        verify(win)
        win.show()
        tryCompare(win, "visible", true)
        verify(!win.dirty)
        return win
    }

    // Every page, at several sizes, without a binding loop: the pages given
    // the window's revision at their creation, read early by their layout
    // (FormLayout), changed it under that binding; a preview's width moved
    // its height and the scroll bar its width (review 2026-12-22, seen in
    // the journal of a real session).
    function test_noPageHasABindingLoop() {
        failOnWarning(/Binding loop/)
        const win = open()
        win.revision += 3 // as the window has counted up by the time a page loads
        const sidebar = findChild(win, "sidebar")
        verify(sidebar)
        for (const size of [[1300, 900], [700, 500], [1600, 1000]]) {
            win.width = size[0]
            win.height = size[1]
            for (let i = 0; i < sidebar.count; ++i) {
                sidebar.currentIndex = i
                wait(50)
            }
        }
        win.close()
    }

    // Nothing changed: Escape closes at once.
    function test_nothingChangedClosesAtOnce() {
        const win = open()
        win.close()
        verify(!win.visible)
    }

    // The launcher changing a setting meanwhile (a moved group renames the
    // start category) is no change of the user's here: nothing to ask
    // (review 2026-12-22, D1).
    function test_aLiveChangeIsNotTheUsers() {
        const win = open()
        live.iconSize = live.iconSize === 1 ? 2 : 1
        verify(!win.dirty)
        win.close()
        verify(!win.visible)
    }

    function test_changedItAsks() {
        const win = open()
        const dialog = findChild(win, "unsavedDialog")
        buffer.showDividers = !buffer.showDividers
        verify(win.dirty)
        win.close()
        verify(win.visible, "it stays")
        tryCompare(dialog, "opened", true)
        // Cancel: back to the settings, nothing lost.
        dialog.reject()
        tryCompare(dialog, "opened", false)
        verify(win.visible && win.dirty)
        // Apply: stored, and closed.
        const changed = buffer.showDividers
        win.close()
        tryCompare(dialog, "opened", true)
        dialog.standardButton(Kirigami.Dialog.Apply).clicked()
        tryCompare(win, "visible", false)
        compare(live.showDividers, changed)
        compare(live.saved, 1)
    }

    function test_discarded() {
        const win = open()
        const before = live.showDividers
        buffer.showDividers = !before
        win.close()
        const dialog = findChild(win, "unsavedDialog")
        tryCompare(dialog, "opened", true)
        dialog.standardButton(Kirigami.Dialog.Discard).clicked()
        tryCompare(win, "visible", false)
        compare(live.showDividers, before)
    }

    // No name in the sidebar is broken in the middle of a word.
    function test_theSidebarIsWideEnough() {
        const win = open()
        const bar = findChild(win, "sidebar")
        tryVerify(() => bar.width >= Math.floor(Kirigami.Units.gridUnit * 7))
        const labels = item => item.children.reduce((out, child) => out.concat(child.objectName === "entryName" ? [child] : labels(child)), [])
        tryVerify(() => labels(bar.contentItem).length >= 6)
        for (const label of labels(bar.contentItem)) {
            verify(!label.truncated, label.text)
            verify(label.lineCount <= label.text.split(" ").length, label.text)
            verify(label.contentWidth <= label.width + 0.5, label.text)
        }
    }

    // By the key, not by close(): and asked once, however often it is pressed.
    function test_escape() {
        const win = open()
        win.requestActivate()
        tryCompare(win, "active", true)
        buffer.showDividers = !buffer.showDividers
        keyClickOn(win)
        const dialog = findChild(win, "unsavedDialog")
        tryCompare(dialog, "opened", true)
        win.close()
        verify(win.visible && dialog.opened)
        dialog.standardButton(Kirigami.Dialog.Discard).clicked()
        tryCompare(win, "visible", false)
    }
    function keyClickOn(win) {
        const event = Qt.createQmlObject("import QtTest; TestEvent {}", testCase)
        event.keyClick(Qt.Key_Escape, Qt.NoModifier, -1)
        event.destroy()
    }

    // OK applies and closes: nothing is left to ask about.
    function test_okDoesNotAsk() {
        const win = open()
        buffer.showDividers = !buffer.showDividers
        findChild(win, "okButton").clicked()
        verify(!win.visible)
        compare(live.showDividers, buffer.showDividers)
    }

    // The Cancel button says what it does.
    function test_theCancelButtonDoesNotAsk() {
        const win = open()
        buffer.showDividers = !buffer.showDividers
        findChild(win, "cancelButton").clicked()
        verify(!win.visible)
    }
}
