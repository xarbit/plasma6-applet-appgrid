/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The daemon's window, loaded from the bundle the daemon loads
    (qrc:/qt/qml/appgrid/Main.qml), on stubs for what main.cpp injects: it
    opens at start unless told not to, follows the single-instance bridge's
    show, hide, toggle and compact toggle, is placed through the window
    configurator on every open, and Escape closes it (review 2026-12-14
    second round, D4-GLM: its lifecycle had no test). Placement on a real
    screen is the configurator's, in C++: by hand.
*/

import QtQuick
import QtTest

import "stubs"

TestCase {
    id: testCase
    name: "StandaloneWindow"
    when: windowShown

    ConfigStub { id: config }

    // AppGridStandalone: the D-Bus requests, as signals.
    QtObject {
        id: standalone
        signal showRequested()
        signal hideRequested()
        signal toggleRequested()
        signal toggleCompactRequested()
        property int settingsOpened: 0
        function openSettings() { settingsOpened++ }
    }

    // WindowConfigurator: records how often the window was placed.
    QtObject {
        id: configurator
        property int configured: 0
        property int positioned: 0
        function configurePanelWindow(window) { configured++ }
        function positionPanelWindow(window, height, offset, screen) { positioned++ }
        function configureFocusHolder(window) {}
    }

    // AppGridController: what the panel reads of it, without models.
    QtObject {
        id: controller
        property var appsModel: null
        property var searchModel: null
        property var menuTreeModel: null
        property var favoritesModel: null
        property var favoritesGroupedModel: null
        property var categoryRowsModel: null
        property var launchState: null
        property var plasmoidClient: null
        property var updateChecker: null
        property bool isUniversalBuild: false
        property var launchService: null
        property var runner: null
        property var systemActions: QtObject {
            function systemInfo(source) { return ({}) }
        }
    }

    function open(props) {
        const c = Qt.createComponent("qrc:/qt/qml/appgrid/Main.qml")
        verify(c.status === Component.Ready, c.errorString())
        const p = Object.assign({
            appGridController: controller,
            appGridConfig: config,
            appGridStandalone: standalone,
            appGridWindow: configurator,
            appGridAutoShow: false,
            appGridStartCompact: false,
        }, props || {})
        const win = createTemporaryObject(c, null, p)
        verify(win)
        return win
    }

    function init() {
        configurator.configured = 0
        configurator.positioned = 0
        standalone.settingsOpened = 0
    }

    // Started for its settings (--configure): the launcher waits for a toggle.
    function test_withoutAutoShowItWaits() {
        const win = open()
        verify(!win.visible)
        compare(configurator.positioned, 0)
    }

    // Started by a toggle or the shortcut: it opens at once, placed.
    function test_autoShowOpensPlaced() {
        const win = open({ appGridAutoShow: true })
        verify(win.visible)
        compare(configurator.configured, 1)
        compare(configurator.positioned, 1)
        verify(!win.mainItem.forceCompact)
    }

    // The bars' dividers cross the frame's padding to the window's edges.
    function test_theDividersReachTheWindowsEdges() {
        const win = open({ appGridAutoShow: true })
        verify(win.leftPadding > 0, "the frame has a padding")
        const line = findChild(win.mainItem, "divider_search")
        // Both waited for: the width is there before the layout has settled.
        tryVerify(() => Math.abs(line.width - win.width) < 1.5
                        && Math.abs(line.mapToItem(null, 0, 0).x) <= 0.5, 2000, "from edge to edge")
    }

    // Started by the compact shortcut (--compact): it opens collapsed.
    function test_autoShowCompactOpensCollapsed() {
        const win = open({ appGridAutoShow: true, appGridStartCompact: true })
        verify(win.visible)
        verify(win.mainItem.forceCompact)
    }

    // Show, hide and toggle from the bridge; every open places it again (the
    // screen may have changed meanwhile).
    function test_followsShowHideAndToggle() {
        const win = open()
        standalone.showRequested()
        verify(win.visible)
        compare(configurator.positioned, 1)
        standalone.showRequested()
        verify(win.visible, "a second show keeps it open")
        compare(configurator.positioned, 2)
        standalone.hideRequested()
        verify(!win.visible)
        standalone.toggleRequested()
        verify(win.visible)
        standalone.toggleRequested()
        verify(!win.visible)
    }

    // The compact toggle opens collapsed and closes like a toggle; a plain
    // open afterwards shows the whole launcher again.
    function test_compactToggle() {
        const win = open()
        standalone.toggleCompactRequested()
        verify(win.visible)
        verify(win.mainItem.forceCompact)
        standalone.toggleCompactRequested()
        verify(!win.visible)
        standalone.toggleRequested()
        verify(win.visible)
        verify(!win.mainItem.forceCompact, "a plain open is not compact")
    }

    // Escape, with nothing left to leave (no selection, no open folder),
    // closes it; the panel's own close does too.
    function test_escapeAndThePanelClose() {
        const win = open({ appGridAutoShow: true })
        const escape = findChild(win, "escapeShortcut")
        verify(escape)
        verify(escape.enabled)
        escape.activated()
        verify(!win.visible)
        standalone.showRequested()
        win.mainItem.closeRequested()
        verify(!win.visible)
        verify(!escape.enabled, "hidden, Escape is not taken")
    }

    // The settings header action opens the settings through the bridge (its
    // own engine, in C++).
    function test_settingsGoThroughTheBridge() {
        const win = open({ appGridAutoShow: true })
        win.mainItem.configureRequested()
        compare(standalone.settingsOpened, 1)
    }
}
