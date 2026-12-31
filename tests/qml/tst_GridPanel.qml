/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Integration harness for GridPanel. Proves the inner-widget decoupling:
    GridPanel loads from pure stubs — a QObject configuration, plain-object
    models, and plain-function callbacks — with no live Plasma plasmoid
    context. Asserts default visibility and that the bulk-launch path fires
    the injected launch service once per sid.
*/

import QtQuick
import QtTest
import org.kde.kirigami as Kirigami

import "stubs"
import "../../package/contents/ui/controllers"
import "../../package/contents/ui/js/constants.js" as Const
import "../../package/contents/ui/js/gridmetrics.js" as GridMetrics

TestCase {
    id: testCase
    name: "GridPanel"

    // launchService.launch spy.
    property var launchedSids: []
    property int appRefreshes: 0
    property var ranCommands: []

    // The settings, as GridPanel's ConfigCache reads them.
    ConfigStub { id: configStub }

    // Stub appsModel — the QML-visible surface of AppFilterModel/AppModel.
    QtObject {
        id: appsModelStub
        property string searchText: ""
        // The word a completion reads from the rows of the last filter pass:
        // no property, as the rows announce nothing to a binding either.
        readonly property var _pass: ({ text: "" })
        function completionFor(q) { return _pass.text === "fi" ? "firefox" : "falkon" }
        property var recentApps: []
        property var favoriteApps: []
        property var hiddenApps: []
        property var launchCounts: []
        property int iconGeneration: 0
        property bool showFavoritesOnly: false
        property bool sortFavoritesAlphabetically: false
        property bool searchShowsHidden: false
        property bool searchDescribesByGenericName: false
        property string searchPlaceholder: ""
        property int sortMode: 0
        property int categoryView: 0
        property string filterCategory: ""

        // Emitted by the production model when the category set changes;
        // CategoryBar connects to it.
        signal categoriesChanged()

        function get(i) { return ({ storageId: "stub-" + i }) }
        function getByStorageId(sid) { return ({ name: "", iconName: "", desktopFile: "", genericName: "", comment: "", installSource: "" }) }
        // The categories of the current mode.
        property var categoryList: []
        function categories() { return categoryList }
        function nonEmptyCategories() { return categoryList }
        // category -> its menu path.
        property var menuPaths: ({})
        function categoryMenuPath(name) { return menuPaths[name] || "" }
        // The category the menu-root apps joined, if any.
        property string rootAppsIn: ""
        function categoryHoldsRootApps(name) { return name !== "" && name === rootAppsIn }
        function rootAppsKey() { return rootAppsIn || "Other" }
        function categoryIcon(name) { return "" }
        function categoryName(key) { return key }
        function isNewApp(sid) { return false }
        function hideApp(i) {}
        function hideByStorageId(sid) {}
        function unhideApp(sid) {}
        function setSearchState(text, category, favoritesOnly) {
            _pass.text = text
            searchText = text
            filterCategory = category
            showFavoritesOnly = favoritesOnly
        }
    }

    // The menu tree (#201), keeping the roots it is asked for.
    ListModel {
        id: menuTreeStub
        property bool hideEmpty: false
        property bool canGoBack: false
        property string currentPath: ""
        property string currentFolderName: ""
        property var rootPaths: []
        property bool withRootApps: false
        function setRootPath(path, withRoot) { rootPaths.push(path); currentPath = path; withRootApps = !!withRoot }
        property var entered: []
        function enterFolder(path) { entered.push(path) }
        function goBack() {}
        property int phasesEnded: 0
        function endEditPhase() { phasesEnded++ }
        function indexOfFolder(path) { return -1 }
        function folderAppIds(path) { return [] }
        property bool editable: false
        property var categories: [{ path: "Help/", name: "Hilfe", icon: "" }]
        property var placed: []
        function placeGroup(path, before) { placed.push(path + ">" + before); return true }
        // Where each app is: given by a test, else two groups each.
        property var places: null
        function placesOf(sid) { return places ? places[sid] || [] : ["Games/Arcade/", "Office/"] }
        property var orders: []
        property bool ordersTaken: true
        function placeApps(path, order) { orders.push(path + " " + order.join(",")); return ordersTaken }
        function groups() { return [] }
        function acceptsApps(path) { return true }
    }

    QtObject {
        id: searchModelStub
        function get(i) { return ({}) }
        function iconNameAt(i) { return "kate" }
    }

    // A search result list with one app, for the Enter tests.
    ListModel {
        id: searchResultsStub
        ListElement { resultType: "app"; sourceIndex: 0; name: "Kate"; iconName: "kate"; subtext: ""; category: ""; storageId: "stub-0"; desktopFile: ""; isNew: false; isHidden: false; shortcutNumber: 1; installSource: ""; runnerActionsCount: 0; isRunnerAction: false; multiLine: false }
        // As the search model's: a call a binding learns nothing from.
        readonly property var _icon: ({ name: "kate" })
        function iconNameAt(i) { return _icon.name }
    }

    // The favourites, for the folder tests: the real grouped model from
    // main.cpp, and the KActivities side stubbed.
    QtObject {
        id: favoritesStub
        property bool enabled: true
        property int count: 4
        function isFavorite(id) { return true }
        function addFavorite(id) {}
        function removeFavorite(id) {}
        property int rechecks: 0
        function recheckFiles() { ++rechecks }
    }
    property bool withFavorites: false
    // A test that gives the bridge favourites does not leave them to the
    // next, also when it fails half way.
    function cleanup() {
        testCase.withFavorites = false
        menuTreeStub.currentPath = ""
        menuTreeStub.canGoBack = false
        configStub.restore()
    }
    // The real category rows (main.cpp): twelve categories C0..C11.
    property bool withRows: false

    function make(searchModel) {
        var c = Qt.createComponent("../../package/contents/ui/views/GridPanel.qml")
        verify(c.status === Component.Ready, "GridPanel load error: " + c.errorString())
        var bridgeStub = ({
            launchService: ({
                launch: function(sid) { testCase.launchedSids.push(sid); return true },
                launchAction: function(sid, actionName) { return false },
                appActions: function(sid) { return [] },
                isFile: function(sid) { return false },
                isAppFile: function(sid) { return false },
                openWithFor: function(sid) { return [] }
            }),
            runner: ({
                setQuery: function(text, isCommand) {},
                run: function(idx) { return false },
                runAction: function(idx, actIdx) { return false },
                favoriteId: function(idx) { return "" },
                busy: false
            }),
            systemActions: ({
                runInTerminal: function(cmd, shell) { testCase.ranCommands.push("t " + cmd) },
                canManageInDiscover: function(sid) { return false },
                openInDiscover: function(sid) {}
            }),
            appsModel: appsModelStub,
            searchModel: searchModel || searchModelStub,
            menuTreeModel: menuTreeStub,
            refreshApps: function() { testCase.appRefreshes++ },
            categoryRowsModel: testCase.withRows ? testCategoryRows : null,
            favoritesModel: testCase.withFavorites ? favoritesStub : null,
            // The usage history on (General - Features).
            appUsage: testUsage,
            favoritesGroupedModel: testCase.withFavorites ? testFavoritesGrouped : null,
            isUniversalBuild: false
        })
        var obj = c.createObject(null, {
            width: 600,
            height: 800,
            configuration: configStub,
            plasmoidBridge: bridgeStub
        })
        verify(obj !== null, "GridPanel create returned null")
        return obj
    }

    // The category bar hides while searching; the daemon window follows the
    // panel's implicitHeight, so the body takes over the bar's space and the
    // window keeps its size as the user types. The layout only settles in a
    // window, so the panel is shown in one.
    function test_searchingKeepsTheContentHeight_data() {
        return [
            { tag: "category bar", catBar: true },
            { tag: "no category bar", catBar: false },
        ]
    }

    function test_searchingKeepsTheContentHeight(data) {
        configStub.showCategoryBar = data.catBar
        var win = Qt.createQmlObject("import QtQuick; Window { width: 800; height: 1200; visible: true }", testCase)
        var p = make()
        p.parent = win.contentItem
        p.sizeToContent = true
        waitForRendering(p)
        var before = p.implicitHeight
        findChild(p, "searchBar").text = "kate"
        verify(p.isSearching, "panel is searching")
        waitForRendering(p)
        tryCompare(p, "implicitHeight", before)
        findChild(p, "searchBar").text = ""
        p.destroy()
        win.destroy()
        configStub.showCategoryBar = false
    }

    // --- the bars' places (#221) ---

    function makeInWindow(props, searchModel) {
        const win = createTemporaryQmlObject("import QtQuick; Window { width: 800; height: 1200; visible: true }", testCase)
        const p = make(searchModel)
        p.parent = win.contentItem
        for (const key in props || {})
            p[key] = props[key]
        p.height = Qt.binding(() => p.implicitHeight)
        waitForRendering(p)
        return p
    }
    function topOf(p, name) { return findChild(p, name).mapToItem(p, 0, 0).y }

    // Every order of the three bars around the apps: each stands where it is
    // put, and neither the panel's height nor the search field moves as the
    // user types.
    function test_everyPlace() {
        configStub.showCategoryBar = true
        configStub.actionsBesideSearch = false
        configStub.headerActions = ["settings"]
        const p = makeInWindow({ sizeToContent: true })
        const names = { search: "searchRow", categories: "categoryBar", actions: "actionBar", apps: "body" }
        const orders = rest => rest.length === 0 ? [[]]
            : rest.reduce((out, part) => out.concat(orders(rest.filter(r => r !== part)).map(o => [part].concat(o))), [])
        const all = orders(Object.keys(names))
        compare(all.length, 24)
        let height = p.implicitHeight
        for (const order of all) {
            const tag = order.join(" ")
            configStub.barPlacement = order
            tryVerify(() => order.every((part, i) => i === 0 || topOf(p, names[part]) > topOf(p, names[order[i - 1]])), 1000, tag)
            tryVerify(() => p.panelHeight === p.implicitHeight, 1000, tag + ": the whole height")
            height = p.implicitHeight
            const field = topOf(p, "searchRow")
            findChild(p, "searchBar").text = "kate"
            waitForRendering(p, 60)
            compare(p.implicitHeight, height, tag + ": the height, searching")
            compare(topOf(p, "searchRow"), field, tag + ": the field, searching")
            verify(!findChild(p, "categoryBar").enabled, "not to be used while searching")
            findChild(p, "searchBar").text = ""
            tryVerify(() => findChild(p, "categoryBar").enabled)
        }
        p.destroy()
    }

    // The text itself stays put at the first letter, as the result's icon
    // comes beside it: with the actions there and with nothing there, at
    // every size of icons.
    function test_theTextStaysAtTheFirstLetter_data() {
        const rows = []
        for (const beside of [true, false])
            // The setting's presets: small, medium, large (the pixel sizes
            // this used were all "large").
            for (const size of [0, 1, 2])
                rows.push({ tag: (beside ? "actions beside, " : "their own bar, ") + size, beside: beside, size: size })
        return rows
    }
    function test_theTextStaysAtTheFirstLetter(data) {
        configStub.actionsBesideSearch = data.beside
        configStub.headerActions = ["settings"]
        configStub.iconSize = data.size
        const p = makeInWindow()
        const bar = findChild(p, "searchBar")
        const at = () => [topOf(p, "searchRow"), findChild(p, "searchRow").height, bar.field.mapToItem(p, 0, 0).y, bar.field.height, p.implicitHeight].join(" ")
        const before = at()
        bar.text = "k"
        tryVerify(() => p.currentResultIcon !== "")
        waitForRendering(p, 200)
        compare(at(), before)
        p.destroy()
    }

    // The result rows are there before the first letter, and that letter
    // fills them: built with it, the field stood still for 70 ms.
    function test_theFirstLetterFillsRowsThatAreThere() {
        const p = makeInWindow({}, searchResultsStub)
        const list = findChild(p, "searchResultsList")
        tryVerify(() => list.itemAtIndex(0) !== null)
        const row = list.itemAtIndex(0)
        verify(!list.visible, "not shown without a search")
        findChild(p, "searchBar").text = "k"
        tryVerify(() => list.visible)
        verify(list.itemAtIndex(0) === row, "the same row")
        p.destroy()
    }

    // The first row another result now, and still the first: its icon beside
    // the field follows.
    function test_theFieldsIconFollowsTheTopResult() {
        const p = make(searchResultsStub)
        findChild(p, "searchBar").text = "k"
        tryCompare(p, "currentResultIcon", "kate")
        searchResultsStub._icon.name = "kwrite"
        searchResultsStub.setProperty(0, "iconName", "kwrite")
        compare(p.currentResultIcon, "kwrite")
        searchResultsStub._icon.name = "kate"
        searchResultsStub.setProperty(0, "iconName", "kate")
        p.destroy()
    }

    // The panel popup: a height of its own, which the bars share with the
    // apps. There too the field stays where it is while one types.
    function test_everyPlaceInThePopup() {
        configStub.showCategoryBar = true
        configStub.actionsBesideSearch = false
        configStub.headerActions = ["settings"]
        const p = makeInWindow({ sizeToContent: false })
        const parts = ["search", "categories", "actions", "apps"]
        for (const height of [420, 1100]) {
            p.height = height
            for (let i = 0; i < 24; ++i) {
                const left = parts.slice()
                const order = [left.splice(i % 4, 1)[0], left.splice(Math.floor(i / 4) % 3, 1)[0]].concat(i < 12 ? left : left.slice().reverse())
                configStub.barPlacement = order
                waitForRendering(p, 60)
                const tag = height + " " + order.join(" ")
                const field = topOf(p, "searchRow")
                const high = findChild(p, "searchRow").height
                findChild(p, "searchBar").text = "kate"
                waitForRendering(p, 60)
                compare(topOf(p, "searchRow"), field, tag)
                compare(findChild(p, "searchRow").height, high, tag)
                findChild(p, "searchBar").text = ""
                waitForRendering(p, 60)
            }
        }
        // And no compact mode, though the launcher window has it on.
        configStub.hideGridWhenEmpty = true
        verify(p.effectiveHideGridWhenEmpty && !p.compactMode)
        p.destroy()
    }

    // The actions beside the search field, in their own bar, or nowhere:
    // one strip, wherever it is.
    function test_theActionsPlace() {
        configStub.headerActions = ["settings"]
        const p = makeInWindow()
        verify(findChild(findChild(p, "searchRow"), "actionStrip"))
        verify(!findChild(p, "actionBar").visible)
        configStub.actionsBesideSearch = false
        tryVerify(() => findChild(p, "actionBar").visible)
        tryVerify(() => !findChild(findChild(p, "searchRow"), "actionStrip"))
        const strip = findChild(findChild(p, "actionBar"), "actionStrip")
        tryVerify(() => findChild(p, "searchBar").width === findChild(p, "searchRow").width, 1000, "nothing beside the field, no gap")
        compare(strip.room, findChild(p, "searchRow").width, "the whole width is theirs")
        // It stays while searching; Shift+Tab reaches it from the field.
        findChild(p, "searchBar").text = "kate"
        verify(findChild(p, "actionBar").visible)
        findChild(p, "searchBar").backtabPressed()
        verify(strip.hasKeyFocus)
        verify(p.consumeEscape(), "Escape goes back to the field first")
        verify(!strip.hasKeyFocus)
        findChild(p, "searchBar").text = ""
        configStub.showActions = false
        tryVerify(() => !findChild(p, "actionBar").visible)
        tryVerify(() => !findChild(p, "actionStrip"))
        p.destroy()
    }

    // The search field below the apps: Up goes into the lowest row in view,
    // Down from the last row comes back.
    function test_theKeysWithTheFieldBelow_data() {
        return [{ tag: "flat grid", view: Const.CategoryView.Flat }, { tag: "sections", view: Const.CategoryView.Titles }]
    }
    function test_theKeysWithTheFieldBelow(data) {
        testCase.withRows = data.view === Const.CategoryView.Titles
        configStub.categoryView = data.view
        configStub.barPlacement = ["categories", "apps", "search"]
        const p = makeInWindow()
        p.height = 800
        const view = p.activeKeyView
        if (!testCase.withRows)
            view.model = 100
        const count = () => testCase.withRows ? view.itemCount : view.count
        const at = () => testCase.withRows ? view.appIndex : view.currentIndex
        tryVerify(() => count() > 10)
        waitForRendering(p, 200)
        findChild(p, "searchBar").moveUp()
        verify(view.activeFocus)
        const entered = at()
        verify(entered > 0, "not the first row: " + entered)
        verify(entered < count() - 5, "not at the end, which is out of view: " + entered)
        keyClick(Qt.Key_Up)
        verify(at() < entered)
        keyClick(Qt.Key_End)
        compare(at(), count() - 1)
        keyClick(Qt.Key_Down)
        verify(findChild(p, "searchBar").field.activeFocus, "back in the field")
        testCase.withRows = false
        p.destroy()
    }

    // The bars' dividers run from edge to edge.
    function test_theDividersReachTheEdges() {
        const p = makeInWindow()
        const line = findChild(p, "divider_search")
        tryVerify(() => line.width === p.width)
        compare(line.mapToItem(p, 0, 0).x, 0)
        p.destroy()
    }

    // Compact mode keeps the search field at the top: the apps open below.
    function test_compactKeepsTheFieldOnTop() {
        configStub.barPlacement = ["categories", "apps", "search"]
        configStub.showCategoryBar = true
        configStub.hideGridWhenEmpty = true
        const p = makeInWindow({ sizeToContent: true })
        const field = topOf(p, "searchRow")
        verify(!findChild(p, "categoryBar").visible)
        verify(p.implicitHeight < 200, "only the field: " + p.implicitHeight)
        findChild(p, "searchBar").moveDown()
        tryVerify(() => findChild(p, "body").visible && findChild(p, "categoryBar").visible)
        compare(topOf(p, "searchRow"), field)
        tryVerify(() => topOf(p, "categoryBar") > field)
        p.destroy()
    }

    // The search commands switched off: "t:ls" is searched, the
    // placeholder does not offer t: (General - Optional Features).
    function test_withoutCommandsEverythingIsSearched() {
        configStub.enableSearchCommands = false
        var p = make()
        const bar = findChild(p, "searchBar")
        verify(!bar.commandsShown, "the placeholder does not offer t:")
        bar.text = "t:ls"
        verify(!p.isCommand)
        tryCompare(appsModelStub, "searchText", "t:ls")
        bar.text = ""
        p.destroy()
        configStub.enableSearchCommands = true
    }

    // The decoupling milestone: GridPanel constructs with no Plasmoid.
    function test_instantiatesFromStubs() {
        var p = make()
        verify(p, "panel instantiated")
        p.destroy()
    }

    // Bulk launch below the confirm threshold runs immediately, launching
    // through the injected service once per sid.
    function test_bulkLaunchFiresCallbacksPerSid() {
        testCase.launchedSids = []
        var p = make()

        p.launchCoordinator.runBulkLaunch(["alpha", "beta", "gamma"])

        compare(testCase.launchedSids.join(","), "alpha,beta,gamma",
                "launchService.launch fired per sid in order")
        p.destroy()
    }

    // The confirm gate: at/above the threshold (4) _requestBulkLaunch must
    // prompt and launch NOTHING — the guard against opening dozens of apps by
    // accident. This is the riskiest path; without the gate it would fire all.
    function test_bulkLaunchAboveThresholdDoesNotLaunch() {
        testCase.launchedSids = []
        var p = make()

        p.launchCoordinator.requestBulkLaunch(["a", "b", "c", "d"]) // 4 == threshold

        compare(testCase.launchedSids.length, 0, "nothing launched above threshold")
        p.destroy()
    }

    // Below the threshold the same gate fires immediately, no prompt.
    function test_bulkLaunchBelowThresholdFiresImmediately() {
        testCase.launchedSids = []
        var p = make()

        p.launchCoordinator.requestBulkLaunch(["a", "b", "c"]) // 3 < threshold

        compare(testCase.launchedSids.join(","), "a,b,c",
                "launchService.launch fired per sid below threshold")
        p.destroy()
    }

    // The grid and the search list swap only once the model's filter
    // matches the search: switching on the live field text showed the
    // search list with the unfiltered apps for a frame, and on clearing
    // rebuilt the grid from the stale search results before the restored
    // filter landed. The inline completion comes from this text's filter
    // pass, never from the rows of the last one.
    function test_theCompletionWaitsForItsPass() {
        appsModelStub.searchText = ""
        configStub.searchInlineCompletion = true
        var p = make()
        var bar = findChild(p, "searchBar")
        // A search already showing: the next keystroke's pass is deferred.
        bar.text = "f"
        tryCompare(appsModelStub, "searchText", "f")
        tryCompare(p, "showSearchResults", true)
        bar.text = "fi"
        compare(p.searchCompletion, "", "not from the last pass's rows")
        tryCompare(p, "searchCompletion", "refox")
        bar.text = ""
        configStub.searchInlineCompletion = false
        p.destroy()
    }

    function test_viewsSwitchAfterFilterApplied() {
        appsModelStub.searchText = ""
        var p = make()
        var bar = findChild(p, "searchBar")
        verify(bar, "search field found")

        // Typing: the filter pass is deferred (Qt.callLater), so right after the
        // keystroke the search list must not show yet with the old query.
        bar.text = "fi"
        verify(!(p.showSearchResults && appsModelStub.searchText !== "fi"),
               "search list shown before the query was applied")
        tryCompare(p, "showSearchResults", true)
        compare(appsModelStub.searchText, "fi")

        // Clearing: the grid must not come back on the stale search filter.
        bar.text = ""
        verify(!(p.showAppGrid && appsModelStub.searchText !== ""),
               "grid shown before the cleared query was applied")
        tryCompare(p, "showAppGrid", true)
        compare(appsModelStub.searchText, "")
        p.destroy()
    }

    // "Start with favorites" opens on the favourites whether the category bar
    // shows or not: without it they are the launcher (#206).
    function test_startsOnTheFavoritesWithOrWithoutTheBar_data() {
        return [
            { tag: "bar, favorites", bar: true, favorites: true },
            { tag: "no bar, favorites", bar: false, favorites: true },
            { tag: "bar, all", bar: true, favorites: false },
            { tag: "no bar, all", bar: false, favorites: false },
        ]
    }
    function test_startsOnTheFavoritesWithOrWithoutTheBar(data) {
        // Starting on the favourites needs them there (Features.startOnFavorites).
        testCase.withFavorites = true
        configStub.showCategoryBar = data.bar
        configStub.startTab = data.favorites ? 1 : 0
        var p = make()
        p.resetState()
        compare(p.isFavoritesActive, data.favorites)
        p.resetOnClose()
        compare(p.isFavoritesActive, data.favorites)
        p.destroy()
        configStub.showCategoryBar = false
        configStub.startTab = 0
    }

    // The start category opens filtered to it, where the current mode has
    // it; one it does not have, or the favourites, open unfiltered (#222).
    function test_startsOnTheStartCategory_data() {
        return [
            { tag: "a known category", start: "Games", favorites: false, filter: "Games" },
            { tag: "unknown in this mode", start: "Spiele", favorites: false, filter: "" },
            { tag: "none set", start: "", favorites: false, filter: "" },
            { tag: "the favourites win", start: "Games", favorites: true, filter: "" },
            { tag: "no bar, no way back: All", start: "Games", favorites: false, filter: "", noBar: true },
        ]
    }
    function test_startsOnTheStartCategory(data) {
        // Starting on the favourites needs them there (Features.startOnFavorites).
        testCase.withFavorites = true
        configStub.showCategoryBar = !data.noBar
        configStub.startTab = data.favorites ? 1 : data.start !== "" ? 2 : 0
        configStub.startCategory = data.start
        appsModelStub.categoryList = ["Games", "Office"]
        var p = make()
        p.resetState()
        compare(appsModelStub.filterCategory, data.filter)
        compare(p.isFavoritesActive, data.favorites)
        p.destroy()
        appsModelStub.categoryList = []
        configStub.startCategory = ""
        configStub.startTab = 0
        configStub.showCategoryBar = false
    }

    // The menus get the panel's dialogs: a group's name, a yes, an icon. A
    // property named like the dialogs' id bound to itself (qmllint's
    // id-shadows-member) and the group edits never showed.
    function test_theMenusHaveTheDialogs() {
        var p = make()
        const menus = findChild(p, "panelMenus")
        const dialogs = findChild(p, "launcherDialogs")
        verify(menus && dialogs)
        compare(menus.launcherDialogs, dialogs)
        p.destroy()
    }

    // A tab's menu knows the bar's tabs: its neighbours, for Move Left /
    // Move Right.
    function test_aTabsMenuKnowsItsNeighbours() {
        appsModelStub.categoryList = ["Office", "Games", "Help"]
        appsModelStub.menuPaths = { Office: "Office/", Games: "Games/", Help: "Help/" }
        var p = make()
        const bar = findChild(p, "categoryBar")
        const menus = findChild(p, "panelMenus")
        bar.refreshCategories()
        bar.categoryMenuRequested("Games")
        compare(menus._menuContext.tabs, ["Office", "Games", "Help"])
        verify(menus.categoryEditing, "the tab's edits")
        compare(menus.categoryEditing.neighbours("Games", menus._menuContext.tabs), { left: "Office/", right: "Help/" })
        menus.close()
        // And its drops go to the menus' rules.
        verify(bar.categoryDropAction && bar.dropOnCategory)
        compare(bar.categoryDropAction("Games", ["x"], "", undefined, false), menus.categoryEditing.dropAction("Games", ["x"], "", undefined, false))
        // A tab dragged along: to the menus, while the menu is arranged.
        verify(!bar.tabsMovable)
        compare(bar.menuGroups, null, "not arranged: the apps' model alone")
        menuTreeStub.editable = true
        verify(bar.tabsMovable)
        compare(bar.menuGroups, menuTreeStub.categories, "arranged: the tree's, at once")
        menuTreeStub.placed = []
        bar.categoryMoved("Games", "Office")
        compare(menuTreeStub.placed, ["Games/>Office/"])
        menuTreeStub.editable = false
        p.destroy()
        appsModelStub.categoryList = []
        appsModelStub.menuPaths = {}
    }

    // While the menu is arranged here, empty categories show: a category
    // just made is empty.
    function test_emptyCategoriesShowWhileArranged() {
        configStub.showCategoryBar = true
        configStub.hideEmptyCategories = true
        var p = make()
        const bar = findChild(p, "categoryBar")
        verify(bar.hideEmptyCategories)
        menuTreeStub.editable = true
        verify(!bar.hideEmptyCategories, "arranged: shown")
        menuTreeStub.editable = false
        verify(bar.hideEmptyCategories)
        p.destroy()
        configStub.showCategoryBar = false
    }

    // From the keyboard: Alt+Menu / Alt+Shift+F10 open the current tab's
    // menu below the tab; All has none.
    function test_aTabsMenuFromTheKeyboard() {
        configStub.showCategoryBar = true
        appsModelStub.categoryList = ["Office", "Games", "Help"]
        appsModelStub.menuPaths = { Office: "Office/", Games: "Games/", Help: "Help/" }
        var p = make()
        const bar = findChild(p, "categoryBar")
        const menus = findChild(p, "panelMenus")
        bar.refreshCategories()
        compare(findChild(p, "tabMenuShortcut").sequences, ["Alt+Menu", "Alt+Shift+F10"])
        menus._menuContext = {}
        p.openCurrentTabMenu()
        compare(menus._menuContext.key, undefined, "All: no menu")
        bar.selectTab("Games")
        p.openCurrentTabMenu()
        compare(menus._menuContext.key, "Games")
        compare(menus._menuContext.tabs, ["Office", "Games", "Help"])
        const tab = bar.tabItem("Games")
        verify(tab)
        const below = tab.mapToItem(menus, 0, tab.height)
        compare(menus._pointer.x, below.x)
        compare(menus._pointer.y, below.y)
        menus.close()
        p.destroy()
        appsModelStub.categoryList = []
        appsModelStub.menuPaths = {}
        configStub.showCategoryBar = false
    }

    // Without All the flat grid shows the first category, and the menu's
    // edits there are that category's - not the whole menu's.
    function test_withoutAllTheFlatGridsScopeIsTheFirstCategory() {
        configStub.enableAllApps = false
        appsModelStub.categoryList = ["Games", "Office"]
        appsModelStub.menuPaths = { Games: "Games", Office: "Office/" }
        var p = make()
        p.resetState()
        tryCompare(findChild(p, "panelMenus").categoryEditing, "flatScope", "Games/")
        p.destroy()
        appsModelStub.categoryList = []
        appsModelStub.menuPaths = {}
        configStub.enableAllApps = true
    }

    // The flat grid's apps for the menu's edits: All the whole menu, a
    // tab its category, the favourites none of the menu's.
    function test_theFlatGridsScope() {
        appsModelStub.categoryList = ["Games", "Office"]
        appsModelStub.menuPaths = { Games: "Games", Office: "Office/", Help: "Help/" }
        var p = make()
        p.resetState()
        const menus = findChild(p, "panelMenus")
        const bar = findChild(p, "categoryBar")
        tryCompare(menus.categoryEditing, "flatScope", "")
        bar.categorySelected("Games")
        tryCompare(menus.categoryEditing, "flatScope", "Games/")
        // A grid's own scope (a section's) reaches the menus, before the
        // flat grid's.
        const host = findChild(p, "gridHost")
        const appMenu = findChild(menus, "appMenu")
        verify(host && appMenu)
        menuTreeStub.editable = true
        host.appMenuRequested("x.desktop", "", [], false, "Office/")
        compare(appMenu.menuFrom, "Office/")
        host.appMenuRequested("x.desktop", "", [], false, undefined)
        compare(appMenu.menuFrom, "Games/Arcade/", "none given: the tab's")
        menus.close()
        // A drop on a tab goes by the scope the drag carries.
        compare(bar.categoryDropAction("Games", ["x.desktop"], "", "Office/", false), "move", "from Office, under the scope given")
        compare(bar.categoryDropAction("Help", ["x.desktop"], "", "", false), "add", "under All: in two, added")
        compare(bar.categoryDropAction("Help", ["x.desktop"], "", "Office/", true), "add", "Ctrl: added")
        menuTreeStub.editable = false
        bar.favoritesToggled(true)
        tryCompare(menus.categoryEditing, "flatScope", null)
        p.destroy()
        appsModelStub.categoryList = []
        appsModelStub.menuPaths = {}
    }

    // The rows set are the rows shown, the Recently Used row among them:
    // its titles, divider and gaps and, in the sections, their first title
    // come on top - from the settings, as they are set.
    function test_theRowsSetAreTheRowsShown_data() {
        const rows = []
        for (const view of [0, 1, 2])
            for (const recents of [false, true])
                for (const titles of [true, false])
                    rows.push({ tag: ["flat", "sections", "folders"][view] + (recents ? ", recents" : "") + (titles ? "" : ", no titles"),
                                view: view, recents: recents, titles: titles })
        return rows
    }
    function test_theRowsSetAreTheRowsShown(data) {
        configStub.categoryView = data.view
        configStub.showRecentApps = data.recents
        configStub.showSectionTitles = data.titles
        var p = make()
        const chrome = GridMetrics.rowsChrome({
            recents: data.recents, recentsOnFavorites: false, sections: data.view === 1, titles: data.titles,
            cellHeight: p.estCellHeight,
            titleHeight: findChild(p, "titleMetric").implicitHeight,
            dividerHeight: findChild(p, "dividerMetric").implicitHeight,
            smallSpacing: Kirigami.Units.smallSpacing, largeSpacing: Kirigami.Units.largeSpacing
        })
        compare(p.bodyHeight, p.estCellHeight * p.sizeRows + chrome)
        verify(chrome < p.estCellHeight, "less than a row on top: " + chrome)
        compare(chrome > 0, data.recents || data.view === 1)
        p.destroy()
    }

    // The pin in the header keeps the launcher open: pressed, the panel is
    // pinned, and its host leaves it up; pressed again, not.
    function test_thePinPinsThePanel() {
        configStub.headerActions = ["pin", "lock"]
        var p = make()
        const strip = findChild(p, "actionStrip")
        verify(strip)
        verify(!p.pinned)
        strip._run("pin")
        verify(p.pinned)
        verify(strip.pinned)
        strip._run("pin")
        verify(!p.pinned)
        p.destroy()
    }

    // Kept open, nothing that ran closes the launcher - an app, a command,
    // a search result, a file opened - and the pin switched off lets it go.
    SignalSpy { id: closeSpy; signalName: "closeRequested" }
    SignalSpy { id: launchCloseSpy; signalName: "launchCloseRequested" }
    function test_keptOpenNothingThatRanClosesIt() {
        configStub.headerActions = ["pin", "lock"]
        var p = make()
        closeSpy.target = p
        launchCloseSpy.target = p
        closeSpy.clear()
        launchCloseSpy.clear()
        p.afterRun(true)
        p.afterRun(false)
        compare([launchCloseSpy.count, closeSpy.count], [1, 1], "not kept open: it closes")
        p.pinned = true
        p.afterRun(true)
        p.afterRun(false)
        compare([launchCloseSpy.count, closeSpy.count], [1, 1], "kept open")
        configStub.headerActions = ["pin:off", "lock"]
        tryVerify(() => !p.pinned, 1000, "the pin gone, it lets go")
        p.destroy()
    }

    // Inside a menu group, as inside a favourites folder, a drag dwelling
    // on the Back header goes up: it is given the launcher's drags.
    function test_theBackHeaderTakesDragsInEveryFolder() {
        configStub.categoryView = 2
        var p = make()
        const drags = Qt.createQmlObject("import QtQuick; QtObject {}", p)
        const host = findChild(p, "gridHost")
        const was = host.dragSource
        host.dragSource = drags
        const menuBar = findChild(findChild(p, "menuFolderView"), "drillBar")
        verify(menuBar)
        compare(menuBar.dragSource, drags, "the menu's groups")
        compare(findChild(findChild(p, "appGridPane"), "drillBar").dragSource, drags, "the favourites' folders")
        // A click on it is the pointer's: the grid selects nothing for it.
        for (const view of ["menuFolderView", "appGridPane"]) {
            const grid = findChild(p, view).grid
            grid.byKey()
            findChild(findChild(p, view), "drillBar").levelClicked()
            verify(!grid.keyboardDriven, view)
        }
        host.dragSource = was
        p.destroy()
        configStub.categoryView = 0
    }

    // The category folders have the Recently Used row too, for All: not
    // under a category's tab. In an open folder AppGridView's rule hides
    // it; with "Start with favorites" it is the favourites' row, never in
    // the folders.
    function test_theFoldersHaveTheRecents() {
        configStub.showCategoryBar = true
        configStub.categoryView = 2
        configStub.showRecentApps = true
        appsModelStub.categoryList = ["Games"]
        appsModelStub.menuPaths = { Games: "Games/" }
        var p = make()
        p.resetState()
        const grid = findChild(p, "menuFolderView").grid
        verify(grid.showRecentApps, "All's top level")
        verify(!grid.recentsOnFavorites)
        findChild(p, "categoryBar").selectTab("Games")
        verify(!grid.showRecentApps, "a category's tab")
        p.resetState()
        verify(grid.showRecentApps)
        configStub.showRecentApps = false
        verify(!grid.showRecentApps, "the setting off")
        // Starting on the favourites, without them: the recents stay on All
        // (Features.recentsOnFavorites).
        configStub.startTab = 1
        verify(!grid.recentsOnFavorites)
        p.destroy()
        configStub.startTab = 0
        appsModelStub.categoryList = []
        appsModelStub.menuPaths = {}
        configStub.categoryView = 0
        configStub.showCategoryBar = false
    }

    // An open group of the menu with nothing in it - a category tab's own
    // too - shows the empty folder's icon, without words, in the middle of
    // the grid; not at the whole menu's top level.
    function test_anEmptyMenuGroupShowsItsIcon() {
        configStub.categoryView = 2
        var p = make()
        const view = findChild(p, "menuFolderView")
        const hint = findChild(view, "emptyGroupMessage")
        verify(hint, "the hint exists")
        verify(!hint.visible, "not at the top level")
        menuTreeStub.currentPath = "Games/"
        tryVerify(() => hint.visible, 2000, "shown in the empty group")
        compare(hint.text, "")
        const grid = view.grid
        const at = hint.mapToItem(grid, 0, 0)
        verify(grid.height > hint.height)
        fuzzyCompare(at.y, (grid.height - hint.height) / 2, 1, "in the middle of the grid")
        menuTreeStub.currentPath = ""
        verify(!hint.visible, "back at the top level")
        p.destroy()
        configStub.categoryView = 0
    }

    // "Also In" opens a group of the menu: its category's tab - the root's
    // apps under "Other" - then the group, when it is below the category.
    function test_aMenuGroupIsOpened() {
        configStub.showCategoryBar = true
        configStub.categoryView = 2
        appsModelStub.categoryList = ["Games", "Office"]
        appsModelStub.menuPaths = { Games: "Games/", Office: "Office/" }
        var p = make()
        p.resetState()
        menuTreeStub.entered = []
        menuTreeStub.rootPaths = []
        p.openMenuGroup("Games/Arcade/")
        compare(findChild(p, "categoryBar").currentTab, "Games")
        compare(menuTreeStub.rootPaths, ["Games/"])
        compare(menuTreeStub.entered, ["Games/Arcade/"])
        menuTreeStub.entered = []
        p.openMenuGroup("Office/")
        compare(findChild(p, "categoryBar").currentTab, "Office")
        compare(menuTreeStub.entered, [], "the category itself: its tab is enough")
        // The root's apps: under the category they joined, else Other.
        appsModelStub.rootAppsIn = "Office"
        p.openMenuGroup("")
        compare(findChild(p, "categoryBar").currentTab, "Office")
        appsModelStub.rootAppsIn = ""
        p.destroy()
        appsModelStub.categoryList = []
        appsModelStub.menuPaths = {}
        configStub.categoryView = 0
        configStub.showCategoryBar = false
    }

    // With the categories grouped into folders the start category roots the
    // folder tree, on open and again after a close (#222).
    function test_startCategoryRootsTheFolderTree() {
        configStub.showCategoryBar = true
        configStub.categoryView = 2
        configStub.startTab = 2
        configStub.startCategory = "Games"
        appsModelStub.categoryList = ["Games", "Office"]
        appsModelStub.menuPaths = { Games: "Games/" }
        menuTreeStub.rootPaths = []
        var p = make()
        p.resetState()
        compare(menuTreeStub.currentPath, "Games/", "rooted on open")
        p.resetOnClose()
        compare(menuTreeStub.currentPath, "Games/", "and still after the close's reset")
        p.destroy()
        appsModelStub.categoryList = []
        appsModelStub.menuPaths = {}
        configStub.startCategory = ""
        configStub.categoryView = 0
        configStub.showCategoryBar = false
    }

    // A category the menu-root apps joined (its folder's caption is the
    // root's label) roots the folder view at the folder with the root apps
    // shown too, as the other views show them under that tab.
    function test_aCategoryWithTheRootAppsShowsThemInItsFolder() {
        configStub.showCategoryBar = true
        configStub.categoryView = 2
        configStub.startTab = 2
        configStub.startCategory = "Sonstiges"
        appsModelStub.categoryList = ["Games", "Sonstiges"]
        appsModelStub.menuPaths = { Games: "Games/", Sonstiges: "Sonstiges/" }
        appsModelStub.rootAppsIn = "Sonstiges"
        menuTreeStub.rootPaths = []
        var p = make()
        p.resetState()
        compare(menuTreeStub.currentPath, "Sonstiges/")
        verify(menuTreeStub.withRootApps, "with the root apps")
        p.destroy()
        appsModelStub.rootAppsIn = ""
        appsModelStub.categoryList = []
        appsModelStub.menuPaths = {}
        configStub.startCategory = ""
        configStub.categoryView = 0
        configStub.showCategoryBar = false
    }

    // The menu-folder grid is a multi-select grid too: Escape clears its
    // selection first, before it climbs out.
    function test_menuFolderSelectionIsTheActiveOne() {
        configStub.showCategoryBar = true
        configStub.categoryView = 2
        configStub.startTab = 2
        configStub.startCategory = "Games"
        appsModelStub.categoryList = ["Games", "Office"]
        appsModelStub.menuPaths = { Games: "Games/" }
        menuTreeStub.rootPaths = []
        var p = make()
        p.resetState()
        verify(p.activeMultiSelectView !== null, "the menu-folder grid")
        p.activeMultiSelectView.selection.toggleSid("a.desktop", 0)
        verify(p.consumeEscape(), "Escape used up by the selection")
        compare(p.activeMultiSelectView.selection.selectionCount, 0)
        p.destroy()
        appsModelStub.categoryList = []
        appsModelStub.menuPaths = {}
        configStub.startCategory = ""
        configStub.categoryView = 0
        configStub.showCategoryBar = false
    }

    // With the category titles, a tab picked in the bar takes the sections
    // to its category - from the top too, not only from below.
    function test_aTabTakesTheSectionsToItsCategory() {
        testCase.withRows = true
        configStub.categoryView = 1
        configStub.showCategoryBar = true
        const keys = []
        for (let i = 0; i < 12; ++i)
            keys.push("C" + i)
        appsModelStub.categoryList = keys
        var p = make()
        try {
            p.parent = testCase.parent
            p.resetState()
            const sections = findChild(p, "categoryGridView")
            verify(sections)
            tryVerify(() => sections.visible && sections.count > 0)
            waitForRendering(sections)
            const bar = findChild(p, "categoryBar")
            for (const key of ["C3", "C5", "C8", "C11"]) {
                bar.categorySelected(key)
                wait(150)
                // At its header - or, near the end, as far down as the list
                // goes with the header in view.
                const row = testCategoryRows.rowForCategory(key)
                const header = sections.itemAtIndex(row)
                verify(header, key + ": its header is laid out")
                verify(header.y >= sections.contentY - 1 && header.y < sections.contentY + sections.height,
                       key + ": its header in view, not the top (y " + sections.contentY + ")")
                verify(sections.indexAt(10, sections.contentY + 5) > 0, key + ": not back at the top")
            }
        } finally {
            p.destroy()
            appsModelStub.categoryList = []
            configStub.showCategoryBar = false
            configStub.categoryView = 0
            testCase.withRows = false
        }
    }

    // An app dragged along the sections, while the menu is arranged here:
    // the apps make room live; let go, its group's order is made in the
    // menu - and refused there, it goes back (#241).
    Item {
        id: sectionDragItem
        width: 10; height: 10
        Drag.dragType: Drag.Internal
        Drag.hotSpot: Qt.point(5, 5)
    }
    function test_anAppIsDraggedAlongTheSections() {
        testCase.withRows = true
        configStub.categoryView = 1
        configStub.showCategoryBar = true
        const keys = []
        for (let i = 0; i < 12; ++i)
            keys.push("C" + i)
        appsModelStub.categoryList = keys
        appsModelStub.menuPaths = { C0: "C0" }
        menuTreeStub.places = { "c0-0.desktop": ["C0/"], "c0-1.desktop": ["C0/"], "c0-2.desktop": ["C0/"] }
        menuTreeStub.orders = []
        menuTreeStub.editable = true
        var p = make()
        try {
            p.parent = testCase.parent
            p.appletInterface = ({ dragSource: hostDragSource })
            p.resetState()
            const sections = findChild(p, "categoryGridView")
            tryVerify(() => sections.visible && sections.count > 0)
            waitForRendering(sections)
            const cellOf = name => {
                const queue = [sections.contentItem]
                while (queue.length > 0) {
                    const it = queue.shift()
                    if (it.appName === name && it.visible)
                        return it
                    for (let i = 0; i < it.children.length; ++i)
                        queue.push(it.children[i])
                }
                return null
            }
            let first = null
            tryVerify(() => (first = cellOf("c0-0.desktop")) !== null, 2000)
            // C0's apps where their slots are: no slide running.
            const appsAtRest = () => ["c0-0.desktop", "c0-1.desktop", "c0-2.desktop"].every(name => {
                const app = cellOf(name)
                const slot = app ? app.parent : null
                if (!slot)
                    return false
                const shown = app.mapToItem(testCase.parent, 0, 0)
                const place = slot.parent.mapToItem(testCase.parent, slot.x, slot.y)
                return Math.abs(shown.x - place.x) < 0.5 && Math.abs(shown.y - place.y) < 0.5
            })
            const third = cellOf("c0-2.desktop")
            const dragTo = (cell, then) => {
                hostDragSource.sourceItem = first
                hostDragSource.sourceStorageId = "c0-0.desktop"
                sectionDragItem.parent = testCase.parent
                sectionDragItem.Drag.source = hostDragSource
                const from = first.mapToItem(testCase.parent, first.width / 2, first.height / 2)
                sectionDragItem.x = from.x - 5
                sectionDragItem.y = from.y - 5
                sectionDragItem.Drag.active = true
                tryVerify(() => testCategoryRows.dragging, 1000, "picked up")
                const to = cell.mapToItem(testCase.parent, cell.width / 2, cell.height / 2)
                sectionDragItem.x = to.x - 5
                sectionDragItem.y = to.y - 5
                // Live: the others moved up, it is where it would go - and
                // c0-1 slides into the first place from the second, as the
                // grids' tiles move (TileMove).
                tryVerify(() => testCategoryRows.dragIndex() === 2, 1000, "where it would go: " + testCategoryRows.dragIndex())
                compare(testCategoryRows.storageIdAt(0), "c0-1.desktop")
                const shownX = () => first.mapToItem(testCase.parent, 0, 0).x
                // The slot (the cell around the app's), where it rests.
                const slot = first.parent
                const placeX = slot.parent.mapToItem(testCase.parent, slot.x, 0).x
                verify(shownX() > placeX + 1, "still on its way from the right: " + shownX() + " " + placeX)
                tryVerify(() => Math.abs(shownX() - placeX) < 0.5, 1000, "slid home")
                then()
                sectionDragItem.Drag.active = false
            }
            // Refused by the menu: back where it was.
            menuTreeStub.ordersTaken = false
            dragTo(third, () => compare(sectionDragItem.Drag.drop(), Qt.IgnoreAction))
            compare(menuTreeStub.orders, ["C0/ c0-1.desktop,c0-2.desktop,c0-0.desktop"])
            verify(!testCategoryRows.dragging)
            compare(testCategoryRows.storageIdAt(0), "c0-0.desktop", "put back")
            // Slid home, as it slid away.
            const home = first.parent
            verify(first.mapToItem(testCase.parent, 0, 0).x > home.parent.mapToItem(testCase.parent, home.x, 0).x + 1, "sliding home")
            // Once the apps have slid home (TileMove).
            tryVerify(appsAtRest, 1000, "slid home")
            // Taken: the order stays as shown.
            menuTreeStub.ordersTaken = true
            menuTreeStub.orders = []
            dragTo(third, () => compare(sectionDragItem.Drag.drop(), Qt.MoveAction))
            compare(menuTreeStub.orders, ["C0/ c0-1.desktop,c0-2.desktop,c0-0.desktop"])
            compare(testCategoryRows.storageIdAt(2), "c0-0.desktop", "as it was let go")
            tryVerify(appsAtRest, 1000, "slid to their places")
            // Back to the start, for the tests after this one (the rows are
            // shared): dragged to the front.
            const back = sections.menuScopeAt(2)
            verify(back === "C0/")
            first = cellOf("c0-0.desktop")
            hostDragSource.sourceItem = first
            sectionDragItem.Drag.source = hostDragSource
            const at = first.mapToItem(testCase.parent, first.width / 2, first.height / 2)
            sectionDragItem.x = at.x - 5
            sectionDragItem.y = at.y - 5
            sectionDragItem.Drag.active = true
            tryVerify(() => testCategoryRows.dragging)
            const front = cellOf("c0-1.desktop").mapToItem(testCase.parent, 2, first.height / 2)
            sectionDragItem.x = front.x - 5
            sectionDragItem.y = front.y - 5
            tryVerify(() => testCategoryRows.dragIndex() === 0, 1000, "back in front")
            sectionDragItem.Drag.drop()
            sectionDragItem.Drag.active = false
            compare(testCategoryRows.storageIdAt(0), "c0-0.desktop")
            // The menu no longer arranged here mid-drag: put back, the
            // sections follow the source again.
            tryVerify(() => Math.abs(first.mapToItem(testCase.parent, 0, 0).x - first.parent.parent.mapToItem(testCase.parent, first.parent.x, 0).x) < 0.5)
            hostDragSource.sourceItem = first
            sectionDragItem.Drag.source = hostDragSource
            sectionDragItem.x = at.x - 5
            sectionDragItem.y = at.y - 5
            sectionDragItem.Drag.active = true
            tryVerify(() => testCategoryRows.dragging)
            menuTreeStub.editable = false
            verify(!testCategoryRows.dragging, "turned off: put back")
            sectionDragItem.Drag.active = false
            menuTreeStub.editable = true
            // And gone mid-drag.
            sectionDragItem.Drag.active = true
            tryVerify(() => testCategoryRows.dragging)
            sectionDragItem.Drag.active = false
            testCategoryRows.beginDrag(0)
            verify(testCategoryRows.dragging)
            p.destroy()
            tryVerify(() => !testCategoryRows.dragging, 1000, "gone: put back")
            p = null
        } finally {
            if (testCategoryRows.dragging)
                testCategoryRows.cancelDrag()
            hostDragSource.sourceItem = null
            hostDragSource.sourceStorageId = ""
            sectionDragItem.parent = testCase
            if (p)
                p.destroy()
            appsModelStub.categoryList = []
            appsModelStub.menuPaths = {}
            menuTreeStub.places = null
            menuTreeStub.editable = false
            configStub.showCategoryBar = false
            configStub.categoryView = 0
            testCase.withRows = false
        }
    }

    // In the sections the tabs follow the scrolling: no All tab, the section
    // at the top marked, the first at the top - and following moves nothing.
    // A tab picked near the end stays marked, though its short section
    // never reaches the top (owner's idea, 2026-12-15).
    function test_theTabsFollowTheSections() {
        testCase.withRows = true
        configStub.categoryView = 1
        configStub.showCategoryBar = true
        const keys = []
        for (let i = 0; i < 12; ++i)
            keys.push("C" + i)
        appsModelStub.categoryList = keys
        var p = make()
        try {
            p.parent = testCase.parent
            p.resetState()
            const sections = findChild(p, "categoryGridView")
            const bar = findChild(p, "categoryBar")
            tryVerify(() => sections.visible && sections.count > 0)
            waitForRendering(sections)
            verify(!bar.showAllTab, "no All tab in the sections")
            // A cell's app is a typed value QML reads by property.
            const first = testCategoryRows.appAt(0)
            compare(first.storageId, "c0-0.desktop")
            compare(first.name, "c0-0.desktop")
            compare(first.proxyIndex, 0)
            let cell = null
            tryVerify(() => {
                const queue = [sections.contentItem]
                while (queue.length > 0) {
                    const it = queue.shift()
                    if (it.appName === "c0-1.desktop" && it.visible) {
                        cell = it
                        return true
                    }
                    for (let i = 0; i < it.children.length; ++i)
                        queue.push(it.children[i])
                }
                return false
            }, 2000, "a cell shows its app")
            // It carries the menu path it is shown under, for a drag onto
            // a tab: its section's - none here, C0 is no group of the menu
            // (null; a cell not told is undefined).
            verify(cell.menuScope === null && sections.menuScopeAt(cell.cellIndex) === null, String(cell.menuScope))
            compare(bar.currentTab, "C0", "the top: the first category")

            // Scrolled by hand to C5's header: C5 marked, the list stays.
            sections.positionViewAtIndex(testCategoryRows.rowForCategory("C5"), ListView.Beginning)
            const y = sections.contentY
            tryCompare(bar, "currentTab", "C5")
            wait(50)
            compare(sections.contentY, y, "following moved nothing")

            // Picked near the end, where its short section never reaches the
            // top: stays the marked one, not the last.
            bar.categorySelected("C10")
            wait(150)
            verify(sections.atYEnd, "at the end of the list")
            verify(sections.indexAt(10, sections.contentY + 1) < testCategoryRows.rowForCategory("C10"), "C10 below the top")
            compare(bar.currentTab, "C10")
        } finally {
            p.destroy()
            appsModelStub.categoryList = []
            configStub.showCategoryBar = false
            configStub.categoryView = 0
            testCase.withRows = false
        }
        // Flat: the All tab is back.
        var flat = make()
        verify(findChild(flat, "categoryBar").showAllTab)
        flat.destroy()
    }

    // The grid knows whether its last input was a key - the folder
    // navigation selects a cell only then. A key says keyboard, a scroll
    // (the touchpad's swipe back comes as one) says pointer.
    function test_theGridTellsKeyFromPointer() {
        var win = Qt.createQmlObject("import QtQuick; Window { width: 600; height: 800; visible: true }", testCase)
        var p = make()
        p.parent = win.contentItem
        waitForRendering(p)
        var grid = findChild(p, "appGrid")
        verify(grid && grid.visible, "the app grid shows")
        grid.forceActiveFocus()
        verify(!grid.keyboardDriven, "nothing pressed yet")
        keyClick(Qt.Key_Down)
        verify(grid.keyboardDriven, "an arrow is a key")
        mouseWheel(grid, 20, 20, 0, -120)
        verify(!grid.keyboardDriven, "a scroll is a pointer")
        keyClick(Qt.Key_Escape)
        verify(grid.keyboardDriven, "Escape is a key")
        p.destroy()
        win.destroy()
    }

    // The launcher window sizes to the settings' columns and rows; the
    // panel popup starts at the defaults whatever they say - it keeps the
    // size it is dragged to.
    function test_thePopupStartsAtTheDefaultSize() {
        configStub.gridColumns = 8
        configStub.gridRows = 6
        var p = make()
        compare(p.sizeColumns, 8)
        compare(p.sizeRows, 6)
        const windowWidth = p.panelWidth
        p.sizedBySettings = false
        compare(p.sizeColumns, Const.POPUP_COLUMNS)
        compare(p.sizeRows, Const.POPUP_ROWS)
        verify(p.panelWidth < windowWidth)
        p.destroy()
        configStub.gridColumns = 6
        configStub.gridRows = 4
    }

    // The favourites switched off (General - Features): the controller has
    // none, so no view, menu or drop target gets them, the bar shows no
    // Favorites tab, and the launcher does not open on them.
    function test_noFavoritesWhenSwitchedOff() {
        testCase.withFavorites = true
        var on = make()
        verify(findChild(on, "gridHost").favoritesManager !== null)
        verify(findChild(on, "categoryBar").favoritesShown)
        on.destroy()
        testCase.withFavorites = false
        configStub.enableFavorites = false
        configStub.startTab = 1
        var off = make()
        compare(findChild(off, "gridHost").favoritesManager, null)
        verify(!findChild(off, "categoryBar").favoritesShown)
        off.resetState()
        verify(!off.isFavoritesActive, "the start tab is not the favourites")
        off.destroy()
        configStub.startTab = 0
        configStub.enableFavorites = true
    }

    // The menus know the favourites tab is shown - no "Hide" there - but
    // not while a search shows its results over it.
    function test_theMenusKnowTheFavoritesTab() {
        const s = makeFavorites()
        const menus = findChild(s.panel, "panelMenus")
        verify(s.panel.isFavoritesActive)
        verify(menus.inFavorites)
        findChild(s.panel, "searchBar").text = "kate"
        tryVerify(() => !menus.inFavorites, 2000, "a search")
        findChild(s.panel, "searchBar").text = ""
        tryVerify(() => menus.inFavorites, 2000)
        dropFavorites(s)
    }

    // Switched off while the Favorites tab is open: the controller's
    // models go (its favoritesChanged), the panel lets go of them and falls
    // back to the start tab; on again, they are back.
    function test_theFavoritesGoWhileShown() {
        const s = makeFavorites()
        verify(s.panel.isFavoritesActive)
        const withThem = s.panel.plasmoidBridge
        configStub.startTab = 0
        s.panel.plasmoidBridge = Object.assign({}, withThem, { favoritesModel: null, favoritesGroupedModel: null })
        compare(findChild(s.panel, "gridHost").favoritesManager, null)
        verify(!s.panel.isFavoritesActive, "back on the start tab")
        verify(!findChild(s.panel, "categoryBar").favoritesShown)
        compare(s.panel.gridModel, s.panel.appsModel)
        s.panel.plasmoidBridge = withThem
        verify(findChild(s.panel, "gridHost").favoritesManager !== null)
        verify(findChild(s.panel, "categoryBar").favoritesShown)
        dropFavorites(s)
    }

    // All switched off (General - Features): the categories are the tabs -
    // no All tab, the bar shows whatever its own setting, and the launcher
    // opens on the first category, which the grid filters to.
    function test_withoutAllTheCategoriesAreTheTabs() {
        configStub.enableAllApps = false
        configStub.showCategoryBar = false
        appsModelStub.categoryList = ["Games", "Office"]
        var p = make()
        p.resetState()
        const bar = findChild(p, "categoryBar")
        verify(bar.visible, "the bar is the way to a category")
        verify(!bar.showAllTab)
        compare(bar.currentTab, "Games")
        compare(appsModelStub.filterCategory, "Games")
        bar.selectTab("Office")
        compare(appsModelStub.filterCategory, "Office")
        p.destroy()
        appsModelStub.categoryList = []
        configStub.enableAllApps = true
    }

    // Each view reads the app list only while it shows: the flat grid,
    // hidden behind the category sections, holds none (10-12 MB measured).
    function test_aHiddenGridHoldsNoApps() {
        configStub.categoryView = 1
        var p = make()
        p.resetState()
        compare(findChild(p, "appGrid").model, null)
        configStub.categoryView = 0
        verify(findChild(p, "appGrid").model !== null)
        p.destroy()
    }

    // Each open reads the apps again if KDE's menu database changed while
    // closed (an app removed, KSycoca's word of it lost); a close does not.
    function test_openingRefreshesTheApps() {
        var p = make()
        testCase.appRefreshes = 0
        p.resetOnClose()
        compare(testCase.appRefreshes, 0)
        p.resetState()
        compare(testCase.appRefreshes, 1)
        p.destroy()
    }

    // A dialog open as the launcher closes is not there the next time (the
    // icon chooser stayed over the grid - owner, 2026-12-23).
    function test_closingClosesTheDialogs() {
        // A dialog opens in a window.
        var win = Qt.createQmlObject("import QtQuick; Window { width: 600; height: 800; visible: true }", testCase)
        var p = make()
        p.parent = win.contentItem
        var dialogs = findChild(p, "launcherDialogs")
        verify(dialogs)
        var edit = null
        for (let i = 0; i < dialogs.data.length; ++i) {
            if (dialogs.data[i].objectName === "editGroupDialog")
                edit = dialogs.data[i]
        }
        verify(edit)
        dialogs.editGroup("New Category", "Games", "games", () => ["games"], () => {})
        tryCompare(edit, "opened", true)
        p.resetOnClose()
        tryCompare(edit, "visible", false)
        p.destroy()
        win.destroy()
    }

    // Closing ends the sitting of menu edits: the next edit saves the menu
    // before it. Opening does not.
    function test_closingEndsTheMenuEditSitting() {
        var p = make()
        menuTreeStub.phasesEnded = 0
        p.resetState()
        compare(menuTreeStub.phasesEnded, 0)
        p.resetOnClose()
        compare(menuTreeStub.phasesEnded, 1)
        p.destroy()
    }

    // What the close reset put at the top is there when the launcher opens,
    // whatever moved it in between (the recents row came back after the
    // search was cleared, and the grid opened at the apps below it).
    function test_theGridOpensAtTheTopTheCloseLeftItAt() {
        var win = Qt.createQmlObject("import QtQuick; Window { width: 600; height: 800; visible: true }", testCase)
        var p = make()
        p.parent = win.contentItem
        waitForRendering(p)
        var grid = findChild(p, "appGrid")
        p.resetOnClose()
        // What the reset's relayout did, not a scroll of the user's.
        grid.contentY = grid.originY + 40
        p.resetState()
        compare(grid.contentY, grid.originY)
        // Opened without a close (a second open call): a scroll stays.
        grid.contentY = grid.originY + 40
        p.resetState()
        compare(grid.contentY, grid.originY + 40)
        p.destroy()
        win.destroy()
    }

    // Without the category bar, the favourites are a switch in the search
    // field and a page beside All - Alt+Left/Right, Ctrl+Tab, a swipe -
    // while nothing is typed; with the bar, its tab.
    SignalSpy { id: shownSpy; signalName: "categoryShown" }
    function test_theFavoritesWithoutTheBar() {
        testCase.withFavorites = true
        configStub.showCategoryBar = false
        var p = make()
        p.resetState()
        const field = findChild(p, "searchBar")
        const toggle = findChild(p, "favoritesSwitch")
        verify(toggle.visible, "the way to the favourites")
        verify(!p.isFavoritesActive)
        verify(!toggle.checked)
        toggle.clicked()
        verify(p.isFavoritesActive)
        verify(toggle.checked, "pressed while they show")
        // Back on All as the bar's All tab: shown anew from its top.
        shownSpy.target = findChild(p, "viewState")
        shownSpy.clear()
        toggle.clicked()
        verify(!p.isFavoritesActive, "again: All")
        compare(shownSpy.count, 1, "All shown from its top, as the bar's tab")
        // A page after All, where their tab would be.
        verify(p.canPageForward && !p.canPageBack)
        p.navigateCategory(1)
        verify(p.isFavoritesActive)
        verify(p.canPageBack && !p.canPageForward)
        p.navigateCategory(-1)
        verify(!p.isFavoritesActive)
        field.text = "kate"
        verify(!toggle.visible, "typing: the clear button's place")
        verify(!p.canPageForward)
        field.text = ""
        configStub.showCategoryBar = true
        verify(!toggle.visible, "with the bar, its tab")
        p.destroy()
        testCase.withFavorites = false
    }

    // Starting on the favourites, the switch is the way to All: All's icon
    // and name, pressed while All shows.
    function test_theSwitchLeadsToAllFromTheFavorites() {
        testCase.withFavorites = true
        configStub.showCategoryBar = false
        configStub.startTab = 1
        var p = make()
        p.resetState()
        const toggle = findChild(p, "favoritesSwitch")
        verify(toggle.visible)
        verify(p.isFavoritesActive, "started on the favourites")
        compare(toggle.icon.name, "applications-all-symbolic")
        compare(toggle.Accessible.name, "All")
        verify(!toggle.checked)
        toggle.clicked()
        verify(!p.isFavoritesActive)
        verify(toggle.checked, "pressed while All shows")
        // All after the favourites, where their tabs would stand.
        verify(p.canPageBack && !p.canPageForward)
        p.navigateCategory(-1)
        verify(p.isFavoritesActive)
        p.destroy()
        testCase.withFavorites = false
        configStub.startTab = 0
    }

    // In compact mode the grid is folded away until it is asked for: the
    // switch opens it, as a tab of the bar does.
    function test_theFavoritesSwitchOpensACompactLauncher() {
        testCase.withFavorites = true
        configStub.showCategoryBar = false
        configStub.hideGridWhenEmpty = true
        var p = make()
        p.sizeToContent = true
        p.resetState()
        verify(p.compactMode)
        const shown = findChild(p, "visibility")
        verify(!shown.gridRevealed)
        findChild(p, "favoritesSwitch").clicked()
        verify(shown.gridRevealed, "the favourites in view")
        p.destroy()
        testCase.withFavorites = false
    }

    // The panel on its Favorites tab, with the real grouped model, in a
    // window (input needs one).
    function makeFavorites() {
        testCase.withFavorites = true
        configStub.startTab = 1
        var win = Qt.createQmlObject("import QtQuick; Window { width: 600; height: 800; visible: true }", testCase)
        var p = make()
        p.parent = win.contentItem
        p.resetState()
        waitForRendering(p)
        return { win: win, panel: p, grid: findChild(p, "appGrid") }
    }
    function dropFavorites(s) {
        testFavoritesGrouped.resetToRoot()
        s.panel.destroy()
        s.win.destroy()
        testCase.withFavorites = false
        configStub.startTab = 0
    }

    // A sideways swipe in the grid pages the tabs, as Alt+Left/Right do:
    // across the Favorites tab too, wherever it sits (first with "Start
    // with favorites", else last), and only where there is a tab that way.
    // Touchpad swipes: sideways scrolls over the grid.
    function pageSwipe(p, step) {
        const pane = p.shownSwipe
        verify(pane, "a grid that pages")
        // Back is left to right: a scroll with a positive x.
        let moved = 0
        for (let i = 0; i < 10; ++i) {
            mouseWheel(pane, pane.width / 2, pane.height / 2, -step * 40, 0)
            moved = Math.max(moved, Math.abs(pane.offset))
            wait(10)
        }
        wait(700)
        // How far the grid followed.
        return moved
    }
    function tabOf(p) {
        return findChild(p, "categoryBar").currentTab
    }
    function test_aSwipeInTheGridPagesTheTabs_data() {
        return [
            { tag: "favorites first", favoritesFirst: true },
            { tag: "favorites last", favoritesFirst: false },
        ]
    }
    function test_aSwipeInTheGridPagesTheTabs(data) {
        testCase.withFavorites = true
        configStub.showCategoryBar = true
        configStub.startTab = data.favoritesFirst ? 1 : 0
        appsModelStub.categoryList = ["Games", "Office"]
        const win = Qt.createQmlObject("import QtQuick; Window { width: 600; height: 800; visible: true }", testCase)
        const p = make()
        p.parent = win.contentItem
        p.resetState()
        waitForRendering(p)
        const bar = findChild(p, "categoryBar")
        const tabs = bar.orderedTabs
        compare(tabs.length, 4, JSON.stringify(tabs))
        compare(tabOf(p), tabs[0], "starts at the first tab")
        compare(pageSwipe(p, -1), 0, "nothing before the first: the grid stays")
        compare(tabOf(p), tabs[0])
        for (let i = 1; i < tabs.length; ++i) {
            pageSwipe(p, 1)
            compare(tabOf(p), tabs[i], "forward to tab " + i)
            compare(p.isFavoritesActive, tabs[i] === bar.favoritesTab)
        }
        compare(pageSwipe(p, 1), 0, "nothing after the last: the grid stays")
        compare(tabOf(p), tabs[tabs.length - 1])
        pageSwipe(p, -1)
        compare(tabOf(p), tabs[tabs.length - 2], "and back")
        p.destroy()
        win.destroy()
        appsModelStub.categoryList = []
        testCase.withFavorites = false
        configStub.startTab = 0
        configStub.showCategoryBar = false
    }

    // Alt held, the window left (Alt+Tab, the launcher pinned open): the
    // release goes elsewhere, and the underlines go with the window.
    function test_theUnderlinesGoWithTheWindow() {
        configStub.showCategoryBar = true
        const win = Qt.createQmlObject("import QtQuick; Window { width: 600; height: 800; visible: true }", testCase)
        const p = make()
        p.parent = win.contentItem
        p.resetState()
        waitForRendering(p)
        win.requestActivate()
        tryVerify(() => win.active, 5000, "the launcher active")
        const bar = findChild(p, "categoryBar")
        keyPress(Qt.Key_Alt)
        verify(bar.altHeld)
        // The window left: the offscreen platform moves no window's focus,
        // so its word that it changed is given here.
        win.activeChanged()
        verify(!bar.altHeld)
        keyRelease(Qt.Key_Alt)
        p.destroy()
        win.destroy()
        configStub.showCategoryBar = false
    }

    // Ctrl+Tab / Ctrl+PgDown and back page the tabs, as in Dolphin, Kate and
    // Konsole - also with the search field focused, which takes Tab itself.
    function test_ctrlTabPagesTheTabs() {
        configStub.showCategoryBar = true
        appsModelStub.categoryList = ["Games", "Office"]
        const win = Qt.createQmlObject("import QtQuick; Window { width: 600; height: 800; visible: true }", testCase)
        const p = make()
        p.parent = win.contentItem
        p.resetState()
        waitForRendering(p)
        win.requestActivate()
        tryVerify(() => win.active)
        const tabs = findChild(p, "categoryBar").orderedTabs
        compare(tabOf(p), tabs[0])
        keyClick(Qt.Key_Tab, Qt.ControlModifier)
        compare(tabOf(p), tabs[1], "Ctrl+Tab")
        keyClick(Qt.Key_PageDown, Qt.ControlModifier)
        compare(tabOf(p), tabs[2], "Ctrl+PgDown")
        keyClick(Qt.Key_Backtab, Qt.ControlModifier | Qt.ShiftModifier)
        compare(tabOf(p), tabs[1], "Ctrl+Shift+Tab")
        keyClick(Qt.Key_PageUp, Qt.ControlModifier)
        compare(tabOf(p), tabs[0], "Ctrl+PgUp")
        p.destroy()
        win.destroy()
        appsModelStub.categoryList = []
        configStub.showCategoryBar = false
    }

    // In the category folders the favourites and the categories are two
    // views: a swipe from one to the other brings the other in sliding.
    function test_aSwipeFromTheFavoritesSlidesTheFoldersIn() {
        testCase.withFavorites = true
        configStub.showCategoryBar = true
        configStub.categoryView = 2
        configStub.startTab = 1
        appsModelStub.categoryList = ["Games", "Office"]
        menuTreeStub.rootPaths = []
        const win = Qt.createQmlObject("import QtQuick; Window { width: 600; height: 800; visible: true }", testCase)
        const p = make()
        p.parent = win.contentItem
        p.resetState()
        waitForRendering(p)
        const favorites = p.shownSwipe
        verify(p.isFavoritesActive)
        for (let i = 0; i < 10; ++i) {
            mouseWheel(favorites, favorites.width / 2, favorites.height / 2, -40, 0)
            wait(10)
        }
        tryVerify(() => !p.isFavoritesActive, 2000, "paged to the categories")
        verify(p.shownSwipe !== favorites, "the folder view shows")
        verify(p.shownSwipe.offset > 0, "and comes in from the right: " + p.shownSwipe.offset)
        tryCompare(p.shownSwipe, "offset", 0, 2000)
        p.destroy()
        win.destroy()
        appsModelStub.categoryList = []
        testCase.withFavorites = false
        configStub.categoryView = 0
        configStub.startTab = 0
        configStub.showCategoryBar = false
    }

    // The icons' moving parts (IconMotion's loader) under @p item that show.
    function shownMotions(item, found) {
        found = found || []
        if (item.objectName === "motion" && item.visible)
            found.push(item)
        for (let i = 0; i < item.children.length; ++i)
            shownMotions(item.children[i], found)
        if (item.contentItem && item.contentItem !== item && item.children.indexOf(item.contentItem) < 0)
            shownMotions(item.contentItem, found)
        return found
    }

    // The shake on open moves every icon shown, in whichever grid shows -
    // app and folder tiles, the favourites, the category sections and their
    // recents - from one signal (CellStyle).
    function test_theShakeReachesEveryGrid_data() {
        return [
            { tag: "favourites, with a folder", favorites: true },
            { tag: "category sections", favorites: false },
        ]
    }
    function test_theShakeReachesEveryGrid(data) {
        configStub.hoverAnimation = Const.HoverAnimation.Shake
        let s
        let p
        if (data.favorites) {
            s = makeFavorites()
            p = s.panel
        } else {
            testCase.withRows = true
            configStub.categoryView = 1
            configStub.showCategoryBar = true
            appsModelStub.categoryList = ["C0", "C1"]
            p = make()
            p.parent = testCase.parent
            p.resetState()
            tryVerify(() => findChild(p, "categoryGridView").count > 0)
            waitForRendering(p)
        }
        try {
            const motions = shownMotions(p)
            verify(motions.length > 2, "icons shown: " + motions.length)
            verify(motions.every(m => !m.active), "none moved yet")
            p.shakeAllIcons()
            const moved = motions.filter(m => m.active).length
            compare(moved, motions.length, "every icon shown moves")
        } finally {
            configStub.hoverAnimation = 0
            if (data.favorites) {
                dropFavorites(s)
            } else {
                p.destroy()
                appsModelStub.categoryList = []
                configStub.showCategoryBar = false
                configStub.categoryView = 0
                testCase.withRows = false
            }
        }
    }

    // The Shuffle swaps icons in the category sections too, not only
    // in the flat grid: within the section view's shown cells.
    function test_theShuffleWorksInTheSections() {
        configStub.hoverAnimation = Const.HoverAnimation.Shuffle
        testCase.withRows = true
        configStub.categoryView = 1
        configStub.showCategoryBar = true
        appsModelStub.categoryList = ["C0", "C1"]
        const p = make()
        try {
            p.parent = testCase.parent
            p.resetState()
            const sections = findChild(p, "categoryGridView")
            tryVerify(() => sections.count > 0)
            waitForRendering(p)
            // A shown app cell of the sections: one the Shuffle knows.
            const look = sections.cellStyle
            const cells = look.shuffle._cells.filter(c => c.visible && look.shuffle._scopeOf(c) === sections)
            verify(cells.length > 1, "app cells in the sections: " + cells.length)
            const cell = cells[0]
            const before = cell.displayIcon
            cell.shakeRequested()
            tryVerify(() => cell.displayIcon !== before, 3000, "its icon swapped")
        } finally {
            p.destroy()
            configStub.hoverAnimation = 0
            appsModelStub.categoryList = []
            configStub.showCategoryBar = false
            configStub.categoryView = 0
            testCase.withRows = false
        }
    }

    SignalSpy { id: emptyAreaSpy; signalName: "emptyAreaContextMenuRequested" }

    // A right click on empty space opens the folder menu - in the gap
    // between two tiles too, which belongs to a cell's rectangle but not to
    // its tile. On a tile, the tile's own menu. An open folder with nothing
    // in it says how to fill it (#243); the top level's "no favorites yet"
    // does not show there.
    function test_anEmptyFolderSaysHowToFillIt() {
        var s = makeFavorites()
        const id = testFavoritesGrouped.createEmptyFolder("Empty")
        testFavoritesGrouped.enterFolder(id)
        // This grid's: every AppGridView has one.
        const hint = findChild(s.grid, "emptyFolderMessage")
        verify(hint, "the hint exists")
        tryVerify(() => hint.visible, 2000, "shown in the empty folder")
        verify(!findChild(s.grid, "noFavoritesMessage").visible)
        testFavoritesGrouped.resetToRoot()
        tryVerify(() => !hint.visible, 2000, "not at the top level")
        testFavoritesGrouped.ungroupFolder(id)
        dropFavorites(s)
    }

    function test_aRightClickOnEmptySpaceOpensTheFolderMenu() {
        var s = makeFavorites()
        verify(s.grid && s.grid.model === testFavoritesGrouped, "the favourites grid")
        tryVerify(() => s.grid.itemAtIndex(1) !== null)
        emptyAreaSpy.target = s.grid
        emptyAreaSpy.clear()
        var cell = s.grid.itemAtIndex(1)
        // The gap at the cell's right edge.
        var gap = cell.mapToItem(s.grid, cell.width - 1, cell.height / 2)
        mouseClick(s.grid, gap.x, gap.y, Qt.RightButton)
        compare(emptyAreaSpy.count, 1, "the gap between tiles is empty space")
        // Below the last row.
        mouseClick(s.grid, s.grid.width / 2, s.grid.height - 5, Qt.RightButton)
        compare(emptyAreaSpy.count, 2, "past the last cell")
        // The tile itself: its own menu, not this one.
        var tile = cell.mapToItem(s.grid, cell.width / 2, cell.height / 2)
        mouseClick(s.grid, tile.x, tile.y, Qt.RightButton)
        compare(emptyAreaSpy.count, 2, "a tile is no empty space")
        keyClick(Qt.Key_Escape) // the tile's menu
        dropFavorites(s)
    }

    // Inside a favourites group: no empty-space menu - their groups are one
    // level (#18); only groups that hold groups (the menu's) have one there.
    function test_noEmptySpaceMenuInsideAFavouritesGroup() {
        var s = makeFavorites()
        const id = testFavoritesGrouped.createEmptyFolder("Empty")
        testFavoritesGrouped.enterFolder(id)
        verify(!testFavoritesGrouped.nestedGroups)
        emptyAreaSpy.target = s.grid
        emptyAreaSpy.clear()
        // What a right click there asks (the open group shows elsewhere).
        s.grid._emptyAreaMenuAt(s.grid.mapToItem(null, s.grid.width / 2, s.grid.height - 5))
        compare(emptyAreaSpy.count, 0)
        testFavoritesGrouped.resetToRoot()
        s.grid._emptyAreaMenuAt(s.grid.mapToItem(null, s.grid.width / 2, s.grid.height - 5))
        compare(emptyAreaSpy.count, 1, "at the top level it opens")
        testFavoritesGrouped.ungroupFolder(id)
        dropFavorites(s)
    }

    // A finger has no right button: a long press on empty space opens the
    // same folder menu, a long press on a tile does not.
    function longPress(target, x, y) {
        const seq = touchEvent(target)
        seq.press(0, target, x, y).commit()
        wait(Qt.styleHints.mousePressAndHoldInterval + 200)
        seq.release(0, target, x, y).commit()
    }
    function test_aLongPressOnEmptySpaceOpensTheFolderMenu() {
        var s = makeFavorites()
        tryVerify(() => s.grid.itemAtIndex(1) !== null)
        emptyAreaSpy.target = s.grid
        emptyAreaSpy.clear()
        var cell = s.grid.itemAtIndex(1)
        var gap = cell.mapToItem(s.grid, cell.width - 1, cell.height / 2)
        longPress(s.grid, gap.x, gap.y)
        compare(emptyAreaSpy.count, 1, "the gap between tiles is empty space")
        longPress(s.grid, s.grid.width / 2, s.grid.height - 5)
        compare(emptyAreaSpy.count, 2, "past the last cell")
        // A plain tap on empty space opens nothing.
        const seq = touchEvent(s.grid)
        seq.press(0, s.grid, s.grid.width / 2, s.grid.height - 5).commit()
        seq.release(0, s.grid, s.grid.width / 2, s.grid.height - 5).commit()
        wait(50)
        compare(emptyAreaSpy.count, 2, "a tap is no menu")
        // A long press on a tile is the tile's (it picks it up), not this.
        const tile = cell.mapToItem(s.grid, cell.width / 2, cell.height / 2)
        longPress(s.grid, tile.x, tile.y)
        compare(emptyAreaSpy.count, 2, "a tile is no empty space")
        keyClick(Qt.Key_Escape)
        dropFavorites(s)
    }

    // The menu key opens the current cell's menu at that cell, not where
    // the pointer last pressed.
    function test_theMenuKeysMenuOpensAtTheCell() {
        var s = makeFavorites()
        const menus = findChild(s.panel, "panelMenus")
        menus._pointer = Qt.point(1, 1)
        s.grid.currentIndex = 1
        verify(s.grid.currentItem)
        verify(s.grid._openCurrentMenu())
        const below = s.grid.currentItem.mapToItem(menus, 0, s.grid.currentItem.height)
        compare(menus._pointer.x, below.x)
        compare(menus._pointer.y, below.y)
        menus.close()
        dropFavorites(s)
    }

    // Escape is the window's Shortcut, which takes the key before the
    // grids' Keys handlers; consumeEscape is its one rule: out of the open
    // folder, as a key - the folder left is selected - and nothing left to
    // leave at the top.
    function test_escapeClimbsOutOfTheFolder() {
        var s = makeFavorites()
        testFavoritesGrouped.enterFolder("f1")
        tryVerify(() => s.panel.favFolderOpen)
        s.grid.byPointer()
        verify(s.panel.consumeEscape(), "used up in the folder")
        tryVerify(() => !testFavoritesGrouped.canGoBack, 2000, "out of the folder")
        verify(s.grid.keyboardDriven, "as a key")
        verify(!s.panel.consumeEscape(), "at the top it closes")
        dropFavorites(s)
    }

    // Files dragged in from another program over a folder's icon at the top
    // level (#243). The real grid: the cells' geometry decides. f1 is the
    // first row, c.desktop the second.
    // The launcher's shared drag state, which the panel takes from its host;
    // the stub host has none.
    DragSource {
        id: hostDragSource
    }
    function externalDragOver(s, row, url) {
        s.panel.appletInterface = ({ dragSource: hostDragSource })
        const area = findChild(s.grid, "favoritesReorderArea")
        verify(area, "the favourites' drop area")
        const cell = s.grid.itemAtIndex(row)
        verify(cell, "a cell at row " + row)
        const fr = cell.foldRect
        const p = cell.mapToItem(area, fr.x + fr.width / 2, fr.y + fr.height / 2)
        const d = { x: p.x, y: p.y, hasUrls: true, urls: [url], source: null,
                    accepted: false, accept: function() { this.accepted = true } }
        verify(area._externalHover(d), "taken")
        verify(d.accepted)
        return { area: area, drag: d, cell: cell }
    }
    function test_aFileHeldOnAFolderGoesIn() {
        const s = makeFavorites()
        const t = externalDragOver(s, 0, "file:///usr/share/applications/x.desktop")
        compare(s.grid.dragSource.foldTargetFolderId, "", "not before the dwell")
        tryCompare(s.grid.dragSource, "foldTargetFolderId", "f1", 3000)
        verify(findChild(t.cell, "folderTile").foldTarget, "the folder lights up")
        t.area._handleGroupedDrop(t.drag)
        compare(testFavoritesGrouped.folderOfMember("x.desktop"), "f1")
        compare(s.grid.dragSource.foldTargetFolderId, "", "the highlight goes")
        testFavoritesGrouped.removeFavorite("x.desktop")
        dropFavorites(s)
    }
    function test_aFileDroppedBeforeTheDwellStaysOut() {
        const s = makeFavorites()
        const t = externalDragOver(s, 0, "file:///usr/share/applications/x.desktop")
        t.area._handleGroupedDrop(t.drag)
        compare(testFavoritesGrouped.folderOfMember("x.desktop"), "", "at the top level")
        testFavoritesGrouped.removeFavorite("x.desktop")
        dropFavorites(s)
    }
    // Held on an app's icon, as a favourite of the grid does: a new folder
    // of that app and the file.
    function test_aFileHeldOnAnAppMakesAFolder() {
        const s = makeFavorites()
        const folders = testFavoritesGrouped.favoriteFolders.length
        const t = externalDragOver(s, 1, "file:///usr/share/applications/x.desktop")
        tryCompare(s.grid.dragSource, "foldTargetStorageId", "c.desktop", 3000)
        t.area._handleGroupedDrop(t.drag)
        compare(testFavoritesGrouped.favoriteFolders.length, folders + 1)
        const folderId = testFavoritesGrouped.folderOfMember("x.desktop")
        verify(folderId !== "" && folderId !== "f1", "in a new folder")
        compare(testFavoritesGrouped.folderOfMember("c.desktop"), folderId, "with the app")
        testFavoritesGrouped.ungroupFolder(folderId)
        testFavoritesGrouped.removeFavorite("x.desktop")
        dropFavorites(s)
    }
    function test_aDragWithoutFilesIsNoTarget() {
        const s = makeFavorites()
        s.panel.appletInterface = ({ dragSource: hostDragSource })
        const area = findChild(s.grid, "favoritesReorderArea")
        const d = { x: 10, y: 10, hasUrls: false, urls: [], source: null,
                    accepted: false, accept: function() { this.accepted = true } }
        verify(!area._externalHover(d))
        verify(!d.accepted)
        dropFavorites(s)
    }

    // Every open asks KIO again about the file favourites: one trashed while
    // the launcher was closed leaves, one restored returns (#243).
    function test_everyOpenRechecksTheFileFavourites() {
        const s = makeFavorites()
        const before = favoritesStub.rechecks
        s.panel.resetState()
        compare(favoritesStub.rechecks, before + 1)
        dropFavorites(s)
    }

    // In an open folder a sideways touchpad scroll swipes back out wherever
    // the pointer is - here over the drill bar, outside the grid.
    function test_aSidewaysScrollOutsideTheGridSwipesOut() {
        var s = makeFavorites()
        testFavoritesGrouped.enterFolder("f1")
        tryVerify(() => s.panel.favFolderOpen)
        waitForRendering(s.panel)
        var top = s.grid.mapToItem(s.panel, 0, 0)
        verify(top.y > 6, "room above the grid")
        for (let i = 0; i < 10; ++i) {
            mouseWheel(s.panel, s.panel.width / 2, top.y - 4, 40, 0)
            wait(10)
        }
        tryVerify(() => !testFavoritesGrouped.canGoBack, 2000, "swiped out of the folder")
        dropFavorites(s)
    }

    // A touchpad swipe in an open folder goes the whole way wherever the
    // pointer is - at the panel's edge, near the grid's left edge (the grid
    // used to slide out from under the pointer and the swipe stalled after
    // its first step), in the middle, at the right. Real touchpad scrolls:
    // pixel deltas in phases.
    function test_aTouchpadSwipeAnywhereInTheFolderGoesTheWholeWay() {
        var s = makeFavorites()
        var swipe = s.panel.openFolderSwipe
        var g = s.grid.mapToItem(s.panel, 0, 0)
        for (let x of [2, 10, 30, 60, 300, s.panel.width - 3]) {
            if (!testFavoritesGrouped.canGoBack)
                testFavoritesGrouped.enterFolder("f1")
            tryVerify(() => s.panel.favFolderOpen && s.panel.openFolderSwipe && s.panel.openFolderSwipe.offset === 0, 3000)
            swipe = s.panel.openFolderSwipe
            waitForRendering(s.panel)
            touchpad.scroll(s.panel, x, g.y + 400, 15, 0, 4)
            compare(Math.round(swipe.offset), 60, "every step taken at x " + x)
            // The grid follows, fading.
            verify(s.grid.opacity < 1, "the grid fades: " + s.grid.opacity)
            wait(450) // it springs back or goes back before the next
        }
        dropFavorites(s)
    }

    // Right to left the launcher mirrors - the grid lays out from the
    // right.
    function test_rightToLeftMirrorsTheLauncher() {
        layoutDirection.setRightToLeft(true)
        try {
            const p = make()
            const grid = findChild(p, "appGrid")
            verify(grid)
            compare(grid.effectiveLayoutDirection, Qt.RightToLeft)
            p.destroy()
        } finally {
            layoutDirection.setRightToLeft(false)
        }
    }

    // The actions left of the search field (#244): the field reads as before,
    // the result's icon comes where they were. Right to left, the other side.
    function test_theActionsBeforeTheField_data() {
        return [{ tag: "left to right", rtl: false }, { tag: "right to left", rtl: true }]
    }
    function test_theActionsBeforeTheField(data) {
        configStub.actionsBesideSearch = true
        configStub.headerActions = ["settings"]
        layoutDirection.setRightToLeft(data.rtl)
        try {
            const p = makeInWindow()
            const bar = findChild(p, "searchBar")
            const x = name => findChild(p, name).mapToItem(p, 0, 0).x
            const before = () => (x("searchBarSlot") < x("searchBar")) !== data.rtl
            verify(!before(), "after the field by default")
            configStub.actionsBeforeSearch = true
            tryVerify(before)
            compare(bar.LayoutMirroring.enabled, data.rtl, "the field reads as the language does")
            bar.text = "k"
            tryVerify(() => p.currentResultIcon !== "")
            verify(before(), "the result's icon there too")
            // In a bar of their own, nothing stands before the field.
            configStub.actionsBesideSearch = false
            tryVerify(() => !before())
            p.destroy()
        } finally {
            configStub.actionsBeforeSearch = false
            configStub.actionsBesideSearch = true
            layoutDirection.setRightToLeft(false)
        }
    }

    // Opening and closing put the panel back to its just-opened state: the
    // search cleared and the views reset, without errors from any of them.
    function test_resetsClearTheSession() {
        var p = make()
        var bar = findChild(p, "searchBar")
        bar.text = "fi"
        p.resetOnClose()
        compare(bar.text, "")
        bar.text = "fi"
        p.resetState()
        compare(bar.text, "")
        p.destroy()
    }

    // A bare "t:" runs nothing and leaves the launcher open; with a
    // command, it runs and closes - as after an app's launch, the focus
    // held for the terminal (#237).
    SignalSpy { id: panelCloseSpy; signalName: "launchCloseRequested" }
    SignalSpy { id: panelPlainCloseSpy; signalName: "closeRequested" }
    function test_aBarePrefixRunsNothing() {
        testCase.ranCommands = []
        var p = make()
        panelCloseSpy.target = p
        panelCloseSpy.clear()
        panelPlainCloseSpy.target = p
        panelPlainCloseSpy.clear()
        var bar = findChild(p, "searchBar")
        for (const bare of ["t:", "t:  "]) {
            bar.text = bare
            tryCompare(p, "isCommand", true)
            bar.accepted()
        }
        compare(testCase.ranCommands.length, 0, "ran: " + JSON.stringify(testCase.ranCommands))
        compare(panelCloseSpy.count, 0)
        bar.text = "t:ls -a"
        tryCompare(p, "isCommand", true)
        verify(findChild(p, "commandView").visible, "it says what Enter does")
        bar.accepted()
        compare(testCase.ranCommands, ["t ls -a"])
        compare(panelCloseSpy.count, 1)
        compare(panelPlainCloseSpy.count, 0)
        p.destroy()
    }

    // Enter after the results show launches the top result.
    function test_enterLaunchesTheTopResult() {
        testCase.launchedSids = []
        appsModelStub.searchText = ""
        var p = make(searchResultsStub)
        var bar = findChild(p, "searchBar")
        bar.text = "kate"
        tryCompare(p, "showSearchResults", true)
        bar.accepted()
        compare(testCase.launchedSids.join(","), "stub-0")
        p.destroy()
    }

    // Enter pressed in the same event-loop turn as the last keystroke (a fast
    // typist, or keys sent in bulk): the Return key event is handled before
    // the deferred search pass. The Enter flushes that pass first and launches
    // the top result, rather than going to the grid and being dropped.
    function test_enterRightAfterTypingIsNotLost() {
        testCase.launchedSids = []
        appsModelStub.searchText = ""
        var p = make(searchResultsStub)
        var bar = findChild(p, "searchBar")
        bar.text = "kate"
        verify(!p.showSearchResults, "the search pass hasn't run yet")
        bar.accepted()
        compare(testCase.launchedSids.join(","), "stub-0", "the early Enter launched the top result")
        verify(p.showSearchResults)
        p.destroy()
    }

    // Down / Tab / Enter in the search field reach the shown grid through one
    // interface; while searching the results list takes them instead.
    function test_keyViewFollowsTheShownView() {
        appsModelStub.searchText = ""
        var p = make()
        tryCompare(p, "showAppGrid", true)
        verify(p.activeKeyView, "the grid takes the keys")
        compare(typeof p.activeKeyView.enterFromSearch, "function")
        compare(typeof p.activeKeyView.activateCurrent, "function")

        findChild(p, "searchBar").text = "fi"
        tryCompare(p, "showSearchResults", true)
        compare(p.activeKeyView, null, "no grid while searching")
        p.destroy()
    }
}
