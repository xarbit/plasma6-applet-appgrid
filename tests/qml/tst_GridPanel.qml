/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Integration harness for GridPanel. Proves the inner-widget decoupling:
    GridPanel loads from pure stubs — a QObject configuration, plain-object
    models, and plain-function callbacks — with no live Plasma plasmoid
    context. Asserts default visibility and that the bulk-launch path fires
    the injected notifyAppLaunched / launchByStorageId callbacks per sid.
*/

import QtQuick
import QtTest
import "panelgeometry.js" as PanelGeometry

TestCase {
    id: testCase
    name: "GridPanel"

    // notifyAppLaunched spy.
    property var launchedSids: []
    property var ranCommands: []

    // Stub configuration — mirrors the ConfigCache `source` surface so
    // GridPanel's single ConfigCache resolves every setting it reads.
    QtObject {
        id: configStub
        property string icon: ""
        property bool useCustomButtonImage: false
        property url customButtonImage: ""
        property string menuLabel: ""
        property bool openOnActiveScreen: false
        property bool showDividers: true
        property int openAnimation: 0
        property bool showScrollbars: true
        property int backgroundOpacity: 90
        property bool enableBlur: true
        property bool enableBackgroundContrast: false
        property bool useThemeBackground: false
        property bool dimBackground: true
        property bool independentTextSize: false
        property int verticalOffset: 0
        property bool showTooltips: true
        property bool hoverHighlight: true
        property bool showNewAppBadge: true
        property bool iconShadow: false
        property bool overrideRadius: false
        property int cornerRadius: 0
        property int iconSize: 64
        property int hoverAnimation: 0
        property bool shakeOnOpen: false
        property int gridColumns: 6
        property int gridRows: 4
        property bool showCategoryBar: false
        property bool hideEmptyCategories: false
        property bool useSystemCategories: false
        property int sortMode: 0
        property bool showRecentApps: false
        property bool hideGridWhenEmpty: false
        property bool startWithFavorites: false
        property var favoriteApps: []
        property bool sortFavoritesAlphabetically: false
        property bool hideLabelsOnFavorites: false
        property bool favoritesPortedToKAstats: true
        property var hiddenApps: []
        property var recentApps: []
        property var knownApps: []
        property var launchCounts: []
        property bool searchAll: false
        property bool useExtraRunners: false
        property bool searchUsesFrecency: false
        property bool searchShowsHidden: false
        property bool searchInlineCompletion: false
        property bool showSearchShortcuts: false
        property bool hideMenuButtonLabel: false
        property string terminalShell: ""
        property var powerButtonOrder: []
        property var powerButtonsHidden: []
        property var headerActions: []
        property bool showActionLabels: false
        property bool checkForUpdates: false
        // One-shot migration flags written by migrations.js on construction.
        property bool powerButtonsMigrated: true
        property bool headerActionsMigrated: true
        property bool iconMigratedFrom17: true
    }

    // Stub appsModel — the QML-visible surface of AppFilterModel/AppModel.
    QtObject {
        id: appsModelStub
        property string searchText: ""
        property var recentApps: []
        readonly property var shownRecentApps: recentApps
        property var groupedByCategory: []
        property var favoriteApps: []
        property var hiddenApps: []
        property var knownApps: []
        property var launchCounts: []
        property int maxRecentApps: 6
        property int iconGeneration: 0
        property bool showFavoritesOnly: false
        property bool sortFavoritesAlphabetically: false
        property bool searchShowsHidden: false
        property int sortMode: 0
        property bool useSystemCategories: false
        property string filterCategory: ""
        property string categoryMenuPath: ""

        // Emitted by the production model when the category set changes;
        // CategoryBar connects to it.
        signal categoriesChanged()

        // launchByStorageId spy.
        property var launchedSids: []

        function get(i) { return ({ storageId: "stub-" + i }) }
        function getByStorageId(sid) { return ({ name: "", iconName: "", desktopFile: "", genericName: "", comment: "", installSource: "" }) }
        function categories() { return [] }
        function nonEmptyCategories() { return [] }
        function categoryMenuPath(name) { return "" }
        function isNewApp(sid) { return false }
        function hideApp(i) {}
        function hideByStorageId(sid) {}
        function unhideApp(sid) {}
        function markAllKnown() {}
        function reloadDefaultApps() {}
        function launch(i) {}
        function launchByStorageId(sid) { appsModelStub.launchedSids.push(sid); return sid !== "gone" }
    }

    QtObject {
        id: searchModelStub
        function get(i) { return ({}) }
    }

    QtObject {
        id: runnerStub
        property string queryString: ""
    }

    function make() {
        var c = Qt.createComponent("../../package/contents/ui/views/GridPanel.qml")
        verify(c.status === Component.Ready, "GridPanel load error: " + c.errorString())
        var bridgeStub = ({
            notifyAppLaunched: function(sid) { testCase.launchedSids.push(sid) },
            runInTerminal: function(cmd, shell) { testCase.ranCommands.push("t:" + cmd) },
            runCommand: function(cmd, shell) { testCase.ranCommands.push(":" + cmd) },
            runRunnerResult: function(idx) { return false },
            runRunnerAction: function(idx, actIdx) { return false },
            runnerSubstitutionText: function(idx) { return "" },
            appActions: function(sid) { return [] },
            launchAppAction: function(sid, actionName) {},
            canManageInDiscover: function(sid) { return false },
            openInDiscover: function(sid) {},
            requestDirectoryListing: function(path) {},
            themeBackgroundCornerRadius: function(imagePath) { return 0 }
        })
        var obj = c.createObject(null, {
            width: 600,
            height: 800,
            appsModel: appsModelStub,
            searchModel: searchModelStub,
            runnerSourceModel: runnerStub,
            configuration: configStub,
            plasmoidBridge: bridgeStub,
            updateChecker: null,
            favoritesClientInstance: "dev.xarbit.appgrid.favorites.instance-test",
            sysInfo: ({})
        })
        verify(obj !== null, "GridPanel create returned null")
        return obj
    }

    function findGrid(item) {
        if (!item) return null
        if (item.cellHeight !== undefined && item.sortFavoritesAlphabetically !== undefined) return item
        for (var i = 0; i < item.children.length; ++i) {
            var grid = findGrid(item.children[i])
            if (grid) return grid
        }
        return null
    }

    // #205: the grid shows the configured number of rows whether or not the
    // category bar is shown, in the centred window and the panel popup.
    function test_visibleRowsHonoured_data() {
        return [
            { tag: "center, category bar", catBar: true, nativePopup: false },
            { tag: "center, no category bar", catBar: false, nativePopup: false },
            { tag: "popup, category bar", catBar: true, nativePopup: true },
            { tag: "popup, no category bar", catBar: false, nativePopup: true },
        ]
    }

    function test_visibleRowsHonoured(data) {
        configStub.showCategoryBar = data.catBar
        var p = make()
        p.nativePopup = data.nativePopup
        p.availableWidth = 4000
        p.availableHeight = 4000
        if (data.nativePopup) {
            p.width = p.implicitWidth
            p.height = p.implicitHeight
        }
        var grid = findGrid(p)
        verify(grid, "grid found")
        waitForRendering(p)
        fuzzyCompare(grid.height / grid.cellHeight, configStub.gridRows, 0.1)
        p.destroy()
        configStub.showCategoryBar = false
    }

    function findSearchBar(item) {
        if (!item) return null
        if (item.field !== undefined && item.text !== undefined && item.field && item.field.text !== undefined) return item
        for (var i = 0; i < item.children.length; ++i) {
            var bar = findSearchBar(item.children[i])
            if (bar) return bar
        }
        return null
    }

    // The category bar hides while searching; the panel keeps its size, with
    // the bar on or off in the settings.
    function test_searchingKeepsThePanelSize_data() {
        return [
            { tag: "center, category bar", catBar: true, nativePopup: false },
            { tag: "center, no category bar", catBar: false, nativePopup: false },
            { tag: "popup, category bar", catBar: true, nativePopup: true },
        ]
    }

    function test_searchingKeepsThePanelSize(data) {
        configStub.showCategoryBar = data.catBar
        var p = make()
        p.nativePopup = data.nativePopup
        p.availableWidth = 4000
        p.availableHeight = 4000
        waitForRendering(p)
        var before = data.nativePopup ? p.implicitHeight : p.height
        var bar = findSearchBar(p)
        verify(bar, "search bar found")
        bar.field.text = "kate"
        verify(p.isSearching, "panel is searching")
        waitForRendering(p)
        compare(data.nativePopup ? p.implicitHeight : p.height, before)
        bar.field.text = ""
        p.destroy()
        configStub.showCategoryBar = false
    }

    // An id that starts nothing (the app was removed) keeps the launcher open
    // (port of main e57796f).
    function test_aLaunchOfNothingDoesNotClose() {
        var p = make()
        var closes = 0
        p.launchCloseRequested.connect(function() { closes++ })
        p.launchAppByStorageId("gone")
        compare(closes, 0)
        p.launchAppByStorageId("kate")
        compare(closes, 1)
        p.destroy()
    }

    // The extra-runner setting turned on with text in the field: the runners
    // are queried without another keystroke (port of main d5ac055).
    function test_runnersFollowTheSetting() {
        var p = make()
        var bar = findSearchBar(p)
        bar.field.text = "fire"
        wait(150)
        compare(runnerStub.queryString, "")
        configStub.useExtraRunners = true
        tryCompare(runnerStub, "queryString", "fire", 1000)
        configStub.useExtraRunners = false
        tryCompare(runnerStub, "queryString", "", 1000)
        bar.field.text = ""
        p.destroy()
    }

    // The decoupling milestone: GridPanel constructs with no Plasmoid.
    function test_instantiatesFromStubs() {
        var p = make()
        verify(p, "panel instantiated")
        p.destroy()
    }

    // Bulk launch below the confirm threshold runs immediately, firing the
    // injected notify + launch callbacks once per sid.
    function test_bulkLaunchFiresCallbacksPerSid() {
        testCase.launchedSids = []
        appsModelStub.launchedSids = []
        var p = make()

        p._runBulkLaunch(["alpha", "beta", "gamma"])

        compare(testCase.launchedSids.join(","), "alpha,beta,gamma",
                "notifyAppLaunched fired per sid in order")
        compare(appsModelStub.launchedSids.join(","), "alpha,beta,gamma",
                "launchByStorageId fired per sid in order")
        p.destroy()
    }

    // A batch that started nothing stays open (port of main 6165a28).
    function test_aBulkLaunchOfNothingDoesNotClose() {
        var p = make()
        var closes = 0
        p.launchCloseRequested.connect(function() { closes++ })
        p._runBulkLaunch(["gone", "gone"])
        compare(closes, 0)
        p.destroy()
    }

    // The confirm gate: at/above the threshold (4) _requestBulkLaunch must
    // prompt and launch NOTHING — the guard against opening dozens of apps by
    // accident. This is the riskiest path; without the gate it would fire all.
    function test_bulkLaunchAboveThresholdDoesNotLaunch() {
        testCase.launchedSids = []
        appsModelStub.launchedSids = []
        var p = make()

        p._requestBulkLaunch(["a", "b", "c", "d"]) // 4 == threshold

        compare(testCase.launchedSids.length, 0, "no notifyAppLaunched above threshold")
        compare(appsModelStub.launchedSids.length, 0, "no launchByStorageId above threshold")
        p.destroy()
    }

    // Below the threshold the same gate fires immediately, no prompt.
    function test_bulkLaunchBelowThresholdFiresImmediately() {
        testCase.launchedSids = []
        appsModelStub.launchedSids = []
        var p = make()

        p._requestBulkLaunch(["a", "b", "c"]) // 3 < threshold

        compare(appsModelStub.launchedSids.join(","), "a,b,c",
                "launchByStorageId fired per sid below threshold")
        p.destroy()
    }

    // Launch paths close through launchCloseRequested (so the centered window
    // can hold focus for the launched app), exactly once, and never through
    // the plain closeRequested.
    function test_launchClosesViaLaunchCloseRequested_data() {
        return [
            { tag: "launchApp", run: function(p) { p.launchApp(0) } },
            { tag: "launchAppByStorageId", run: function(p) { p.launchAppByStorageId("alpha") } },
            { tag: "bulkLaunch", run: function(p) { p._runBulkLaunch(["a", "b"]) } }
        ]
    }

    function test_launchClosesViaLaunchCloseRequested(data) {
        var p = make()
        var launchCloses = 0
        var plainCloses = 0
        p.launchCloseRequested.connect(function() { launchCloses++ })
        p.closeRequested.connect(function() { plainCloses++ })

        data.run(p)

        compare(launchCloses, 1, "one launchCloseRequested per launch action")
        compare(plainCloses, 0, "no plain closeRequested on launch")
        p.destroy()
    }

    // Turning "Show recently used apps" off hides the row: the model is fed an
    // empty list so recents don't drop out of the grid. That must not be
    // written back into the stored list, or the user's history is gone when
    // the row is turned on again.
    function test_hiddenRecentsRowKeepsStoredRecents() {
        configStub.showRecentApps = false
        configStub.recentApps = ["a.desktop", "b.desktop"]
        appsModelStub.recentApps = ["a.desktop", "b.desktop"]
        var p = make()  // Component.onCompleted runs syncModelFromConfig()
        compare(appsModelStub.recentApps.length, 0, "the hidden row feeds the model nothing")
        compare(configStub.recentApps.join(","), "a.desktop,b.desktop",
                "the stored recents survive while the row is hidden")
        p.destroy()
        configStub.recentApps = []
        appsModelStub.recentApps = []
    }

    // Enter on a bare "t:" or ":" runs nothing, so it must not close the
    // launcher either; with a command it runs it and closes.
    function test_enterOnEmptyCommandPrefixKeepsTheLauncherOpen_data() {
        return [
            { tag: "t: empty", text: "t:", ran: "", closes: 0 },
            { tag: ": empty", text: ":", ran: "", closes: 0 },
            { tag: "t: ls", text: "t:ls", ran: "t:ls", closes: 1 },
            { tag: ": ls", text: ":ls", ran: ":ls", closes: 1 },
        ]
    }

    function test_enterOnEmptyCommandPrefixKeepsTheLauncherOpen(data) {
        testCase.ranCommands = []
        var p = make()
        var closes = 0
        p.closeRequested.connect(function() { closes++ })
        var bar = findChild(p, "searchBar")
        verify(bar !== null, "searchBar")
        bar.text = data.text
        bar.accepted()
        compare(testCase.ranCommands.join(","), data.ran)
        compare(closes, data.closes)
        p.destroy()
    }

    // The "Open in Compact Mode" shortcut forces compact mode while the
    // setting is off; Up then collapses the revealed grid like the setting.
    function test_compactShortcutUpCollapsesTheGrid() {
        configStub.hideGridWhenEmpty = false
        var p = make()
        p.forceCompact = true
        p._gridRevealed = true
        var bar = findChild(p, "searchBar")
        bar.moveUp()
        compare(p._gridRevealed, false, "Up collapses the grid in a forced compact session")
        p.destroy()
    }

    // The window's Escape shortcut asks the panel first: a selection is
    // cleared and Escape stops there; with none, Escape closes.
    function test_escapeClearsSelectionBeforeClosing() {
        var p = make()
        var grid = p.activeMultiSelectView
        verify(grid !== null, "a grid hosts the selection")
        grid.toggleSelectionAt(0)
        verify(grid.selectionCount > 0, "one app selected")
        compare(p.consumeEscape(), true, "first Escape clears the selection")
        compare(grid.selectionCount, 0)
        compare(p.consumeEscape(), false, "second Escape is left to close")
        p.destroy()
    }

    // --- GridWindow (the centered variant's window) ---

    QtObject {
        id: appletStub
        property var dragSource: null
        property bool isDragInFlight: false
        property bool gridOpen: false
        property var win: null
        function closeWindow() { gridOpen = false; if (win) win.closeGrid() }
        function openWindow() { gridOpen = true; win.showGrid() }
        function toggle() { if (gridOpen) closeWindow(); else openWindow() }
    }

    function windowBridge() {
        return ({
            isWayland: false,
            notifyAppLaunched: function(sid) {}, runInTerminal: function(cmd, shell) {},
            runCommand: function(cmd, shell) {}, runRunnerResult: function(idx) { return false },
            runRunnerAction: function(idx, actIdx) { return false },
            runnerSubstitutionText: function(idx) { return "" }, appActions: function(sid) { return [] },
            launchAppAction: function(sid, actionName) {}, canManageInDiscover: function(sid) { return false },
            openInDiscover: function(sid) {}, requestDirectoryListing: function(path) {},
            themeBackgroundCornerRadius: function(imagePath) { return 0 },
            configureWindow: function(w) {}, updateWindowScreen: function(w, a) {},
            targetScreenGeometry: function(a) { return ({ x: 0, y: 0, width: 1280, height: 768 }) },
            setBackgroundEffects: function() {}, setInputRect: function() {},
            windowDevicePixelRatio: function(w) { return 1 }
        })
    }

    // A second toggle while the close animation still plays reopens the
    // window; the close animation finishing afterwards must not hide it.
    function test_reopenDuringCloseAnimationStaysOpen() {
        configStub.openAnimation = 2
        var c = Qt.createComponent("../../package/contents/ui/views/GridWindow.qml")
        verify(c.status === Component.Ready, "GridWindow load error: " + c.errorString())
        var w = c.createObject(testCase, {
            appletInterface: appletStub, appsModel: appsModelStub, searchModel: searchModelStub,
            runnerSourceModel: runnerStub, configuration: configStub, plasmoidBridge: windowBridge(),
            updateChecker: null, favoritesClientInstance: "dev.xarbit.appgrid.favorites.instance-test",
            sysInfo: ({})
        })
        verify(w)
        appletStub.win = w
        appletStub.toggle()          // open
        wait(800)
        verify(w.visible, "open")
        appletStub.toggle()          // close: the animation starts
        wait(20)
        appletStub.toggle()          // reopen while it plays
        wait(1200)
        verify(appletStub.gridOpen, "the applet thinks it is open")
        verify(w.visible, "and the window is shown")
        appletStub.toggle()
        wait(800)
        verify(!w.visible, "the next toggle closes it")
        appletStub.win = null
        w.destroy()
        configStub.openAnimation = 0
    }

    // Compact mode with a panel taller than 90 % of the screen (many rows,
    // large icons, a small screen): the search bar must stay on screen,
    // where the capped full panel puts it.
    function test_tallCompactPanelStaysOnScreen() {
        configStub.hideGridWhenEmpty = true
        configStub.gridRows = 10
        var p = make()
        p.availableWidth = 1366
        p.availableHeight = 768
        // As GridWindow places it.
        var offset = PanelGeometry.verticalOffset(0, 768, p.fullHeight)
        var rect = PanelGeometry.panelRect(1366, 768, p.width, p.height, offset, p.compactShift, 1)
        verify(rect.y >= 0, "compact panel top " + rect.y + " is on screen")
        verify(rect.y + rect.h <= 768, "and its bottom too")
        p.destroy()
        configStub.hideGridWhenEmpty = false
        configStub.gridRows = 4
    }
}
