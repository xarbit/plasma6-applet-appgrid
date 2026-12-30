/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Grid panel content shared by the two AppGrid hosts — the Panel applet and the
    standalone daemon. Always hosted inside a Plasma surface that draws its own
    themed background, blur and shadow, so the panel itself is a plain transparent,
    chromeless Item.
*/

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.core as PlasmaCore
import dev.xarbit.appgrid.models

import "../controllers"
import "../widgets"
import "../js/recentsrow.js" as RecentsRow
import "../js/searchtext.js" as SearchText
import "../js/constants.js" as Const
import "../js/headeractions.js" as HeaderLogic
import "../js/gridmetrics.js" as GridMetrics

Item {
    id: panel

    // Right to left the whole launcher mirrors: Qt Quick does not on its
    // own, and Plasma opts in only at the roots it owns (an applet's popup)
    // - the daemon's window was never mirrored. The grids, the recents row
    // and Alt+arrows already follow the effective direction; the category
    // strip keeps its own geometry.
    LayoutMirroring.enabled: Application.layoutDirection === Qt.RightToLeft
    LayoutMirroring.childrenInherit: true

    signal closeRequested()
    // Close after launching an app. Separate from closeRequested() so the
    // standalone window can keep focus until the launched app takes it over.
    signal launchCloseRequested()
    // Kept open (the "pin" header action): nothing that ran closes it - an
    // app, a command, a search result, a file opened (afterRun) - and the
    // host leaves it up when it loses the focus. Escape, the launcher's
    // shortcut and the session actions still close it. Gone with the pin's
    // button: switched off in the settings, nothing could let it go.
    property bool pinned: false
    readonly property bool _pinShown: !!actionStrip && actionStrip.pinShown
    on_PinShownChanged: if (!_pinShown) pinned = false
    // Something ran: the launcher closes, unless it is kept open. @p launched
    // a program, whose window gets the focus (launchCloseRequested, #237).
    function afterRun(launched) {
        if (pinned)
            return
        if (launched)
            launchCloseRequested()
        else
            closeRequested()
    }
    // Plasmoid root. Deliberately `var`, not typed as PlasmoidItem,
    // for two reasons: typing it would force every consumer to import
    // `org.kde.plasma.plasmoid`, and keeping the contract structural lets
    // tests pass plain QtObject mocks that expose the same properties
    // (dragSource, isDragInFlight, closeWindow(), favoritesDragProxy, …).
    property var appletInterface: null
    readonly property var dragSource: appletInterface ? appletInterface.dragSource : null

    // The shake on open: every icon shown, in whichever grid shows.
    function shakeAllIcons() {
        look.shakeAll()
    }

    // The launcher controller (AppGridController): its models and services.
    // Both hosts inject theirs (the panel applet's Plasmoid.controller, the
    // daemon's own); tests inject a plain object with the same names. Injected
    // rather than reached through Plasmoid.* so the panel doesn't grab its
    // dependencies from a global.
    required property var plasmoidBridge
    readonly property var appsModel: plasmoidBridge ? plasmoidBridge.appsModel : null
    readonly property var searchModel: plasmoidBridge ? plasmoidBridge.searchModel : null
    // Null on distro packages, which have no update checker.
    readonly property var updateChecker: plasmoidBridge && plasmoidBridge.isUniversalBuild ? plasmoidBridge.updateChecker : null

    // The settings object (Plasmoid.configuration, or the daemon's). Read
    // only, through ConfigCache (`config`) below; the hidden apps are
    // written by LaunchStateStore in C++, the app usage is KActivities'.
    required property var configuration

    // -- Configuration (single source of truth for all config reads) --
    ConfigCache { id: config; source: panel.configuration }

    // One-shot override set by the secondary "Open in Compact Mode" global
    // shortcut. While true, the panel behaves as if hideGridWhenEmpty were
    // enabled, regardless of the persisted config. Set again on every open
    // (the variant's), so the next normal open uses the user's chosen mode.
    property bool forceCompact: false
    readonly property bool effectiveHideGridWhenEmpty: config.hideGridWhenEmpty || forceCompact
    // The launcher window's only: the panel popup, whose size is Plasma's,
    // reads the same setting and has no compact mode.
    readonly property bool compactMode: sizeToContent && effectiveHideGridWhenEmpty

    // How the apps show (the categoryView setting): one flat grid, a section
    // per category, or the categories as folders. The category views follow
    // the menu editor's order; the sort is the flat grid's.
    readonly property bool categorySections: config.categoryView === Const.CategoryView.Titles
    readonly property bool categoryFolders: config.categoryView === Const.CategoryView.Folders

    // -- View state --
    // Which views show is VisibilityState's (`visibility`), compact mode
    // included: it hides the grid and category chrome until the user types,
    // or pops the grid open (gridRevealed) with Down or the wheel.
    // Blank is not a search: as the filter and the ranker read it.
    readonly property bool isSearching: SearchText.isSearch(searchBar.text)
    // The views switch between grid and search list on the search the model
    // has actually been filtered with, not the live field text: the filter
    // pass is deferred (see SearchPipeline), and switching early showed the
    // search list on the unfiltered apps, or rebuilt the grid from the stale
    // search results before the restored filter landed.
    readonly property bool _searchApplied: SearchText.isSearch(current.searchText)
    readonly property bool isFavoritesActive: current.favorites

    // The selected tab and the applied search; the apps model's filter
    // follows from them (see ViewState).
    ViewState {
        id: current
        objectName: "viewState"
        appsModel: panel.appsModel
        isCommand: panel.isCommand
        // Only the flat grid filters on a tab: the sections scroll to it,
        // the folders open it.
        categoryFilters: !panel.categoryFolders && !panel.categorySections
        // None picked shows everything - but where the categories are the
        // tabs, the first.
        noneShowsAll: !features.categoriesAreTheTabs
        firstCategory: categoryBar.categoryList.length > 0 ? categoryBar.categoryList[0] : ""
        categoryTabs: categoryBar.categoryList
    }

    VisibilityState {
        id: visibility
        objectName: "visibility"
        sizeToContent: panel.sizeToContent
        hideGridWhenEmpty: panel.effectiveHideGridWhenEmpty
        showCategoryBar: features.categoryBar
        isSearching: panel._searchApplied
        isCommand: panel.isCommand
        isFavoritesActive: panel.isFavoritesActive
        categorySections: panel.categorySections
        categoryFolders: panel.categoryFolders
    }

    readonly property alias showAppGrid: visibility.appGridVisible

    // True while the menu folder view is inside a sub-folder: Esc climbs out a
    // level instead of closing (#201; see consumeEscape), like favFolderOpen
    // for a favourites folder.
    readonly property bool menuFolderCanGoBack: visibility.menuFolderVisible && menuFolderView.canGoBack
    readonly property alias showSearchResults: visibility.searchResultsVisible

    readonly property string currentResultIcon: {
        if (!showSearchResults || !panel.searchModel || searchResultsList.count <= 0)
            return ""
        // Announced with every change of the rows, also where the row stays
        // the first and is another result now.
        const icon = panel.searchModel.iconNameAt(Math.max(0, searchResultsList.selectedRow))
        return icon.length > 0 ? icon : Const.DEFAULT_ICON
    }

    // Inline-completion suffix for the search field, shown ghosted and accepted
    // with Tab. Completes the typed text to the best matching name, term or
    // word of the ranked apps (AppFilterModel.completionFor) — so "te"
    // completes to "terminal" even when the top result is an app named
    // "Ghostty" that matched via its terminal keyword. Empty for a command or
    // when nothing matches.
    readonly property string searchCompletion: {
        if (!config.searchInlineCompletion || !showSearchResults || panel.isCommand || !panel.appsModel)
            return ""
        // Use the live field text (not the coalesced searchText): the ghost's
        // position tracks the caret every frame, so its content must update the
        // same frame or it visibly shakes. completionFor() only scans the top 25
        // rows, so it's cheap enough to run synchronously — the heavy filter pass
        // is what's deferred via Qt.callLater, not this.
        const q = searchBar.text
        if (q.length === 0)
            return ""
        // Only once the filter pass for this text has run: before it, the
        // rows are the last text's (the pass is deferred), and the word
        // came from them - "f" completed to the alphabetical first app, not
        // the best match. The model says so itself: the view state has the
        // text a moment before it filters, and "sys" changed to "web"
        // completed to nothing. The pass runs before the next frame, so
        // nothing blank is ever drawn.
        if (panel.appsModel.searchText !== q)
            return ""
        const word = panel.appsModel.completionFor(q)
        return word.length > q.length ? word.substring(q.length) : ""
    }

    // The field text to the grid filter (deferred) and KRunner (debounced).
    SearchPipeline {
        id: searchPipeline
        viewState: current
        runner: panel.plasmoidBridge ? panel.plasmoidBridge.runner : null
        searchModel: panel.searchModel
        isCommand: panel.isCommand
    }

    // Whichever grid view currently owns a SelectionState — used to route
    // menu-driven selection toggles. The search and the t: command's views resolve to
    // null because they don't host multi-select; callers treat that as a
    // silent no-op.
    readonly property var activeMultiSelectView: showAppGrid ? appGridPane.grid
                                              : visibility.categorySectionsVisible ? categoryGridView
                                              : visibility.menuFolderVisible ? menuFolderView.grid
                                              : null

    // Escape clears a multi-selection, then climbs out of an open folder,
    // before it closes the launcher. The window-level Escape Shortcut wins
    // over the grids' Keys handlers (Qt offers the key to the shortcut map
    // first) and also fires while the search field has focus, so the
    // shortcuts ask here. Returns true when Escape was used up.
    function consumeEscape() {
        // In the header actions: back to the search field first.
        if (actionStrip && actionStrip.hasKeyFocus) {
            focusSearchField()
            return true
        }
        const v = activeMultiSelectView
        if (v && v.selection && v.selection.consumeEscape())
            return true
        if (favFolderOpen) {
            appGridPane.goBack()
            return true
        }
        if (menuFolderCanGoBack) {
            menuFolderView.goBack()
            return true
        }
        return false
    }
    // The view the keyboard reaches from the search field (Down, Tab, Enter),
    // or null while searching. Each has enterFromSearch(), enterFromBelow()
    // and activateCurrent().
    readonly property var activeKeyView: showAppGrid ? appGridPane.grid
                                       : visibility.categorySectionsVisible ? categoryGridView
                                       : visibility.menuFolderVisible ? menuFolderView
                                       : null

    // -- Icon size mapping (0=Small/medium, 1=Medium/large, 2=Large/huge) --
    GridSizes {
        id: sizes
        preset: config.iconSize
        independentTextSize: config.independentTextSize
        reduceGridSpacing: config.reduceGridSpacing
        columns: panel.sizeColumns
    }
    readonly property real gridIconSize: sizes.icon

    // -- Density scaler: drives content-sizing (fonts, secondary icons)
    // across the panel from the user's icon-size preference. Anchored at
    // Large=1.0 (the previous default) so existing-user appearance is
    // preserved; smaller icon presets scale content proportionally
    // smaller. Each consumer keeps its own intrinsic multiplier (e.g.
    // search field's 1.3, category button's 1.1) in code and applies
    // densityScale on top.
    // Control elements (close button, power buttons, pagination dots)
    // stay fixed. independentTextSize pins this to 1.0 so the Size preset
    // changes only the app icons, not text/spacing (#167). The curve and
    // the #167 gate live in Scale.textScale (single, tested policy).
    readonly property real densityScale: sizes.textScale

    // What every grid reads from the panel, and where its requests go.
    GridHost {
        id: gridHost
        objectName: "gridHost"
        appsModel: panel.appsModel
        favoritesManager: panel.shownFavorites
        launchState: panel.plasmoidBridge ? panel.plasmoidBridge.launchState : null
        appUsage: panel.plasmoidBridge ? panel.plasmoidBridge.appUsage : null
        dragSource: panel.dragSource
        searchField: searchBar.field
        fieldBelow: bars.searchBelow
        cellStyle: look
        columns: panel.sizeColumns
        recentAppsCount: config.recentAppsCount
        hideFavoriteRecents: config.hideFavoritesFromRecents && !!panel.shownFavorites
        onLaunchAppRequested: index => launcher.launchApp(index)
        onLaunchRequested: storageId => launcher.launchAppByStorageId(storageId)
        onBulkLaunchRequested: sids => launcher.requestBulkLaunch(sids)
        onCategoryNavRequested: direction => panel.navigateCategory(direction)
        onAppMenuRequested: (storageId, desktopFile, selectedSids, fromRecents, menuScope) =>
            menus.showForApp(storageId, desktopFile, selectedSids, true, fromRecents, menuScope)
        onMenuAnchorRequested: (item, x, y) => menus.anchorAt(item, x, y)
    }

    // How every view draws its cells and rows, from the settings.
    CellStyle {
        id: look
        iconSize: panel.gridIconSize
        fontScale: panel.densityScale
        hoverAnimation: config.hoverAnimation
        shadowEnabled: config.iconShadow
        hoverHighlight: config.hoverHighlight
        showTooltips: config.showTooltips
        showDividers: config.showDividers
        showSectionTitles: config.showSectionTitles
        iconsOwnSpeed: config.iconsOwnSpeed
        reduceGridSpacing: config.reduceGridSpacing
        showScrollbars: config.showScrollbars
        shuffle.overlay: shuffleOverlay
    }
    // The Shuffle's icons fly across it, over every grid.
    ShuffleOverlay {
        id: shuffleOverlay
        ownSpeed: config.iconsOwnSpeed
        anchors.fill: parent
        z: 10
        iconSize: look.iconSize
    }

    // The keys pressed in the search field, to the results, the shown grid
    // or as a command to the terminal.
    SearchKeyRouter {
        id: searchKeys
        pipeline: searchPipeline
        results: searchResultsList
        keyView: panel.activeKeyView
        fieldBelow: bars.searchBelow
        isCommand: panel.isCommand
        resultsShown: panel.showSearchResults
        searching: panel.isSearching
        collapsible: panel.compactMode
        collapsed: visibility.emptyHidden
        revealed: visibility.gridRevealed
        onLaunchResultRequested: index => launcher.launchSearchResult(index)
        onRunRequested: {
            // A bare "t:" runs nothing: stay open.
            if (terminalCommand.argument.length === 0)
                return
            panel.plasmoidBridge.systemActions.runInTerminal(terminalCommand.argument, config.terminalShell)
            // A program started: closed as after an app's launch, the focus
            // held for its window (#237).
            panel.afterRun(true)
        }
        onRevealRequested: revealed => visibility.gridRevealed = revealed
    }

    // -- A command for the terminal (t:) instead of a search --
    TerminalCommand { id: terminalCommand; input: searchBar.text; enabled: features.searchCommands }
    readonly property alias isCommand: terminalCommand.active

    // Raised by the "settings" header action; the host opens its settings
    // surface (the daemon's window, or the applet config for the panel variant).
    signal configureRequested()

    // Forwarded to VisibilityState: the daemon (sizeToContent) opts the grid into
    // compact-collapse-when-empty, so its fixed PlasmaWindow shrinks to the header
    // and grows when the grid reveals. The panel-plasmoid variant leaves it off —
    // Plasma owns the popup size; implicitHeight only seeds it.
    property bool sizeToContent: false

    // Icon-based estimate avoids the circular dependency panel width →
    // grid cellWidth → grid width → panel width. estCellHeight must match
    // AppGridView.cellHeight with labels visible (gridUnit too small per
    // row would accumulate and clip the bottom row).
    readonly property real estCellWidth: sizes.cellWidth
    readonly property real estCellHeight: sizes.cellHeight

    readonly property real panelMargin: Kirigami.Units.largeSpacing
    // The columns and rows the settings set size the launcher window; the
    // panel popup starts at the defaults and keeps the size it is dragged
    // to (Plasma's), so its settings do not offer them.
    property bool sizedBySettings: true
    readonly property int sizeColumns: sizedBySettings ? config.gridColumns : Const.POPUP_COLUMNS
    readonly property int sizeRows: sizedBySettings ? config.gridRows : Const.POPUP_ROWS
    readonly property real panelWidth: sizes.rowWidth + panelMargin * 2
    // Each full-height body view carries this as Layout.preferredHeight, so
    // the panel sizes to header(natural) + rows*cell — visible-rows
    // honoured whatever header chrome shows (#205); the titles around the
    // Recently Used row and the sections' first title come on top
    // (GridMetrics.rowsChrome).
    readonly property real bodyHeight: estCellHeight * sizeRows + rowsChrome
    readonly property real rowsChrome: GridMetrics.rowsChrome({
        recents: features.recents,
        recentsOnFavorites: features.recentsOnFavorites,
        sections: categorySections,
        titles: config.showSectionTitles,
        cellHeight: estCellHeight,
        titleHeight: titleMetric.implicitHeight,
        dividerHeight: dividerMetric.implicitHeight,
        smallSpacing: Kirigami.Units.smallSpacing,
        largeSpacing: Kirigami.Units.largeSpacing
    })
    // A title and a divider as the grids draw them, measured for
    // rowsChrome; never shown.
    SectionLabel { id: titleMetric; objectName: "titleMetric"; visible: false; text: "M" }
    HorizontalDivider { id: dividerMetric; objectName: "dividerMetric"; visible: false }
    // Where the bars stand, and which show (#221). While one that is on in
    // the settings is away (the category bar, searching), the body takes over
    // its space, so the daemon window, which follows implicitHeight, keeps
    // its size as the user types.
    BarPlacement {
        id: bars
        objectName: "bars"
        stored: config.barPlacement
        actionsBeside: config.actionsBesideSearch
        // Compact mode is the search field alone until the apps show: they
        // open below it, wherever it stands otherwise (owner, 2026-12-21).
        searchFirst: panel.compactMode
        categories: features.categoryBar
        categoriesShown: visibility.catBarVisible
        actions: !!panel.actionStrip && panel.actionStrip.hasActions
        bodyShown: visibility.bodyVisible
        heights: ({
            search: Math.max(searchBar.implicitHeight, searchBarSlot.fixedHeight),
            categories: categoryBar.implicitHeight,
            actions: actionBar.implicitHeight
        })
        dividerHeight: searchDivider.implicitHeight
        spacing: Kirigami.Units.largeSpacing
    }
    // The header's actions, beside the search field or in their own bar.
    readonly property ActionStrip actionStrip: (bars.actionsBeside ? searchBarSlot.stripItem : actionBar.item) as ActionStrip

    // Full (grid-shown) height — used only to position the daemon window so a
    // start-compact reveal grows downward without drift. Real header items, no
    // units estimate.
    readonly property real panelHeight: panelMargin * 2 + bodyHeight + bars.fullHeight

    // Only seed the *initial* popup size via implicitWidth/Height and leave
    // width/height + preferred size unbound, so Plasma's own popup-resize
    // persistence owns it. A hard preferred-size binding re-asserted the estimate
    // on every layout pass (e.g. a monitor wake) and snapped the user's edge-drag
    // back, shrinking the popup (#146).
    implicitWidth: panelWidth
    // Natural content height — pixel-perfect, and compact (no body view visible)
    // collapses to header-only on its own (#205). Daemon window reads it; panel
    // popup seeds from it.
    implicitHeight: contentLayout.implicitHeight + panelMargin * 2

    Layout.preferredWidth: -1
    Layout.preferredHeight: -1
    Layout.minimumWidth: Kirigami.Units.gridUnit * 12
    Layout.minimumHeight: Kirigami.Units.gridUnit * 12

    Kirigami.Theme.colorSet: Kirigami.Theme.View
    Kirigami.Theme.inherit: false

    // Compact mode: wheel toggles the grid while the search field has
    // focus and there's no active query — down reveals, up collapses,
    // mirroring the Down/Up-arrow behavior. Once typing starts, wheel
    // events fall through so the search results list can scroll.
    WheelHandler {
        enabled: panel.compactMode && !panel.isSearching
                 && searchBar.field.activeFocus
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
        onWheel: function(event) {
            visibility.gridRevealed = event.angleDelta.y < 0
            event.accepted = true
        }
    }

    // Swallow right-clicks on empty panel area so they don't bubble up
    // to Plasma's containment ("Configure Widget", "Remove Widget", …) —
    // Kickoff / KRunner do the same so right-clicking inside the popup
    // never surfaces a widget-management menu. Child delegates (icons,
    // search rows, category items) install their own right-click
    // handlers and so win the gesture before this one fires. (#158)
    TapHandler {
        acceptedButtons: Qt.RightButton
        // Right clicks only: a finger has no buttons, and this took its taps.
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad | PointerDevice.Stylus
        gesturePolicy: TapHandler.WithinBounds
        onTapped: { }
    }

    // Pushes the persisted settings into the model. syncModelFromConfig stays as
    // the public entry point — the daemon calls it when the settings window edits
    // config. (Launch state — hidden/recent/counts — is synced separately
    // by AppGridController via the shared LaunchStateStore.)
    ModelConfigSync {
        id: modelSync
        appsModel: panel.appsModel
        cfg: config
        sortMode: features.sortMode
    }
    function syncModelFromConfig() { modelSync.sync() }

    Component.onCompleted: syncModelFromConfig()

    // What the launcher has (General - Features): what each view reads.
    Features {
        id: features
        settings: config
        favoritesModel: panel.plasmoidBridge ? panel.plasmoidBridge.favoritesModel : null
        categorySections: panel.categorySections
        appUsage: panel.plasmoidBridge ? panel.plasmoidBridge.appUsage : null
    }

    // -- KActivities-backed favorites (always the source of truth) --
    FavoritesManager {
        id: favorites
        sharedFavoritesModel: panel.plasmoidBridge ? panel.plasmoidBridge.favoritesModel : null
        favoritesGroupedModel: panel.favoritesGroupedModel
    }
    // The favourites as every view, menu and drop target gets them: none
    // while the controller has none - switched off (General - Features), it
    // does not make them at all. Their checks for a manager take that as "no
    // favourites": no entries, no Ctrl+D, no drop. The one place QML learns
    // of it.
    readonly property var shownFavorites: features.favorites ? favorites : null
    // Switched off while on their tab: back to the start tab, which is not
    // the favourites now (Features.startOnFavorites).
    onShownFavoritesChanged: if (!shownFavorites && current.favorites) _applyStartState()

    // Favourites folders (issue #18). The C++ grouped model (shared by both
    // variants via the bridge) composes KAStats favourites with the folder
    // layout. One model owns the favourites tab: the grouped model in both
    // grouping states. Its groupingEnabled flag (bound below from
    // favoriteFoldersEnabled) folds folders into tiles or expands them
    // inline, so toggling grouping keeps a single layout and order (issue
    // #200); sortAlphabetically sorts its rows by name. Alpha-sort fell
    // back to the flat appsModel, which holds menu apps only: a
    // preferred:// favourite, an action or a document vanished.
    readonly property var favoritesGroupedModel: panel.plasmoidBridge
        ? panel.plasmoidBridge.favoritesGroupedModel : null
    readonly property bool useFavoritesGrouped: !!favoritesGroupedModel
    Binding {
        target: panel.favoritesGroupedModel
        property: "sortAlphabetically"
        value: config.sortFavoritesAlphabetically
        when: panel.favoritesGroupedModel
        restoreMode: Binding.RestoreNone
    }
    Binding {
        target: panel.favoritesGroupedModel
        property: "groupingEnabled"
        value: config.favoriteFoldersEnabled
        when: panel.favoritesGroupedModel
        restoreMode: Binding.RestoreNone
    }
    // The model that drives the main grid: the grouped favourites model on the
    // favourites tab, else the filtered app model (All / categories / alpha-sorted
    // favourites).
    readonly property var gridModel: !isFavoritesActive ? appsModel
        : (useFavoritesGrouped ? favoritesGroupedModel : appsModel)
    // Inside a favourites folder (#18): feeds the variants' Escape Shortcut,
    // which yields so Esc climbs out of the folder.
    readonly property bool favFolderOpen: appGridPane.folderOpen

    // A sideways touchpad scroll swipes out of an open folder wherever the
    // pointer is: over the grid its wheel handler takes it, and this one
    // everywhere else - the margins, the drill bar, the window's edges
    // (near an edge the swipe did nothing). The host's window may reach
    // past the panel (the daemon's frame padding): it feeds the same swipe
    // there (openFolderSwipe).
    readonly property PageSwipe openFolderSwipe: favFolderOpen ? appGridPane.swipe
        : menuFolderCanGoBack ? menuFolderView.swipe : null
    SidewaysSwipeCatcher {
        anchors.fill: parent
        z: -1
        swipe: panel.openFolderSwipe
    }
    Connections {
        target: panel.favoritesGroupedModel
        ignoreUnknownSignals: true
        // Prompt for a name as soon as a folder is created (drag-fold, menu, empty).
        function onFolderCreated(folderId) { dialogs.renameFolder(folderId) }
    }
    // Leaving the favourites tab drops back to the folder top level.
    onIsFavoritesActiveChanged: if (!isFavoritesActive && favoritesGroupedModel) favoritesGroupedModel.resetToRoot()

    // #193: drop a favorite into the launcher's empty space (anywhere that isn't
    // the favorites grid, but inside the window) to remove it. Lowest z, so the
    // grid's own reorder DropArea catches reorders first; a drop the compositor
    // routes outside the window never reaches here, so it stays put. Acts only on
    // an own drag whose source is actually a favorite — other drops fall through.
    // Dropping a dragged favourite or folder on empty space removes it.
    FavoriteRemoveArea {
        anchors.fill: parent
        z: -10
        // Only while the favourites grid is on screen (its whole purpose): in
        // any other view, dragging an app that happens to be a favourite must
        // not arm a red ✕ across the grid.
        enabled: !!panel.shownFavorites && favorites.sharedFavoritesModel !== null && panel.isFavoritesActive
        dragSource: panel.dragSource
        favoritesManager: panel.shownFavorites
    }

    // Back to the just-opened state on every show or hide: no menu or dialog
    // open, the search input empty (SearchBar.onTextChanged propagates the
    // empty string into appsModel and the runners) and the compact grid
    // collapsed.
    function _resetSession() {
        menus.close()
        dialogs.closeAll()
        if (actionStrip)
            actionStrip.closeMenus()
        searchBar.text = ""
        visibility.gridRevealed = false
    }

    // Done on close (not open) so the height/scroll transitions back to
    // the compact-mode starting state are invisible behind the fade-out
    // instead of flashing on the next open.
    function resetOnClose() {
        _resetSession()
        // The visible state reset happens HERE, while the popup is hidden behind
        // the fade-out, so the next open shows a clean grid instead of flashing
        // the refresh as it appears. The views back to their top first, then
        // to the start tab, which may root or scroll them again (#222).
        _resetGridUiState()
        // The sitting of menu edits ends: the next edit saves the menu
        // before it (MenuStore::endEditPhase).
        if (plasmoidBridge && plasmoidBridge.menuTreeModel)
            plasmoidBridge.menuTreeModel.endEditPhase()
        // Kept at the top until the next open (settleTop in resetState):
        // what this close resets is laid out after it, the recents row
        // back once the search is cleared.
        appGridPane.grid.pinTop()
        categoryGridView.pinTop()
        menuFolderView.grid.pinTop()
        _applyStartState()
    }

    // Start tab + cleared live filter. Idempotent — the model setters no-op when
    // the value is unchanged — so it's safe to run on open too: it reflects a
    // config change made while closed without refreshing when nothing changed.
    // Favourites open with or without the category bar: without it they are
    // the launcher (the search still finds every app) - #206.
    // The start tab, and the category bar scrolled to it (#222).
    // A start category only with the category bar, the way back out of it.
    function _applyStartState() {
        current.reset(features.startOnFavorites,
                      config.startTab === 2 && features.categoryStart ? config.startCategory : "")
        categoryBar.scrollToSelected()
    }

    // Where a chosen or start category takes the views (#222): the flat grid
    // filters (the view state does that), the folder tree roots at it, the
    // sections scroll to it.
    Connections {
        target: current
        function onCategoryShown(key) {
            if (panel.categoryFolders)
                menuFolderView.showCategory(key)
            else if (panel.categorySections)
                categoryGridView.showCategory(key)
        }
    }

    // Scrolling the category sections: the bar marks the section at the top
    // and keeps its tab in view.
    Connections {
        target: categoryGridView
        function onTopCategoryChanged() {
            if (!panel.categorySections || !categoryGridView.visible)
                return
            current.followCategory(categoryGridView.topCategory)
            categoryBar.scrollToSelected()
        }
    }

    // A group of the menu ("Also In"): its category's tab - the root's apps
    // are under "Other" - then the group itself, when it is below it.
    function openMenuGroup(path) {
        const top = path.split("/")[0]
        current.selectCategory(top !== "" ? top : appsModel.rootAppsKey())
        const tree = panel.plasmoidBridge ? panel.plasmoidBridge.menuTreeModel : null
        if (tree && path !== "" && path !== top + "/")
            tree.enterFolder(path)
    }

    // Pure UI-state reset (scroll, selection, category view). Close-only: running
    // it on open would visibly jump the grid as the popup appears.
    function _resetGridUiState() {
        categoryBar.altHeld = false
        appGridPane.reset()
        look.shuffle.clear()
        searchResultsList.resetView()
        categoryGridView.resetView()
        menuFolderView.reset()
    }

    // -- Reset state (called when showing the grid) --
    function resetState() {
        _resetSession()

        // The heavy grid UI reset (scroll/selection/category view) already ran on
        // the previous close, while hidden. Here we only pick up config that may
        // have changed while closed (sort, columns, default-tab) and re-apply the
        // start tab/filter — both idempotent, so an unchanged-config open does no
        // visible refresh. Default apps refresh on KSycoca/kdeglobals, not here (#200).
        syncModelFromConfig()
        _applyStartState()
        // The views at the top the close put them at, now that what it
        // reset is laid out: the recents row in view. Before the start
        // category's scroll, which is queued.
        appGridPane.grid.settleTop()
        categoryGridView.settleTop()
        menuFolderView.grid.settleTop()
        // A file favourite deleted or trashed while closed leaves, one
        // restored returns: asked of KIO in the background (#243).
        if (plasmoidBridge && plasmoidBridge.favoritesModel)
            plasmoidBridge.favoritesModel.recheckFiles()
        // Most Used sorted from the first frame, not while seen (#242).
        if (plasmoidBridge && plasmoidBridge.appUsage)
            plasmoidBridge.appUsage.refresh()
        // An app removed or added while closed, though KSycoca's word of it
        // was lost: the apps read again if the menu database changed.
        if (plasmoidBridge && plasmoidBridge.refreshApps)
            plasmoidBridge.refreshApps()

        focusSearchField()
    }

    // Give the search field keyboard focus so typing searches right away.
    function focusSearchField() {
        searchBar.field.forceActiveFocus()
    }

    // Launch routing (single + bulk, the bulk confirm threshold) lives in the
    // coordinator; the panel keeps the UI side effects it signals — the
    // search-field paste and the confirm dialog.
    // The category tabs' edits while the menu is arranged here (#241).
    CategoryEditing {
        id: tabEditing
        appsModel: panel.appsModel
        menuTree: panel.plasmoidBridge ? panel.plasmoidBridge.menuTreeModel : null
        menuGroupsShown: visibility.menuFolderVisible
        // The flat grid's apps are the selected tab's category's (All: the
        // whole menu); none of the menu's where it shows favourites.
        flatScope: visibility.appGridVisible && !panel.isFavoritesActive
                   ? (current.shownCategory ? groupOf(current.shownCategory) || null : "") : null
    }

    LaunchCoordinator {
        id: launcher
        appsModel: panel.appsModel
        searchModel: panel.searchModel
        plasmoidBridge: panel.plasmoidBridge
        onLaunchCloseRequested: panel.afterRun(true)
        onCloseRequested: panel.afterRun(false)
        onSubstitutionRequested: function(text, cursorPosition) {
            searchBar.field.text = text
            searchBar.field.cursorPosition = cursorPosition
        }
        onBulkLaunchConfirmRequested: function(sids, fromFolder) {
            dialogs.confirmBulkLaunch(sids, fromFolder)
        }
    }
    // For tests: the launch routing as the panel wired it.
    readonly property alias launchCoordinator: launcher

    // Eat clicks so they don't pass through the panel
    MouseArea { anchors.fill: parent }

    // Without the category bar, the favourites are a switch in the search
    // field (SearchBar.favoritesSwitch) and a page beside All: the only way
    // to them. Not while searching - the results show then.
    readonly property bool favoritesSwitch: features.favoritesSwitch
    readonly property bool _favoritesPaging: favoritesSwitch && !isSearching
    // The favourites stand where their tab would: first when the launcher
    // starts there.
    readonly property bool _favoritesBefore: features.startOnFavorites

    // Page the category bar by direction (-1 / +1) when it is visible — the
    // single entry point for panel Alt+Left/Right and the grid's
    // categoryNavRequested signal. Without the bar, between the favourites
    // and All.
    function navigateCategory(direction) {
        if (visibility.catBarVisible)
            categoryBar.selectAdjacentCategory(direction)
        else if (direction < 0 ? canPageBack : canPageForward)
            showFavorites(!current.favorites)
    }
    // The favourites, or All, as the bar's tabs pick them: All at its top
    // (the folders' root, the sections' start), the grid open in compact
    // mode, and typing in the search field.
    function showFavorites(active) {
        if (active)
            current.selectFavorites(true)
        else
            current.selectCategory("")
        visibility.gridRevealed = true
        searchBar.field.forceActiveFocus()
    }

    // A sideways swipe in a grid pages the tabs as Alt+Left/Right does,
    // only where there is a tab that way. Inside the grid only: the catcher
    // around it (openFolderSwipe) is for folders.
    readonly property bool canPageBack: visibility.catBarVisible ? categoryBar.previousTab !== ""
        : _favoritesPaging && current.favorites !== _favoritesBefore
    readonly property bool canPageForward: visibility.catBarVisible ? categoryBar.nextTab !== ""
        : _favoritesPaging && current.favorites === _favoritesBefore
    // The swipe of the grid shown now: favourites and the flat apps share
    // one, the category folders have their own, the sections none.
    readonly property PageSwipe shownSwipe: appGridPane.visible ? appGridPane.swipe
        : menuFolderView.visible ? menuFolderView.swipe : null
    function pageBySwipe(step) {
        const before = shownSwipe
        navigateCategory(step)
        // Another view took over (the favourites and the category folders):
        // its grid comes in as the swiped one would have.
        if (shownSwipe && shownSwipe !== before)
            shownSwipe.enterAfter(step < 0)
    }

    // Category bar keyboard navigation: Alt+letter mnemonics, Alt+Left/Right.
    Keys.onPressed: function(event) {
        if (event.key === Qt.Key_Alt)
            categoryBar.altHeld = true
        if (!(event.modifiers & Qt.AltModifier) || (!visibility.catBarVisible && !_favoritesPaging))
            return
        if (visibility.catBarVisible && categoryBar.isMnemonicKey(event.key)) {
            if (categoryBar.selectByMnemonic(event.key))
                event.accepted = true
        } else if (event.key === Qt.Key_Left || event.key === Qt.Key_Right) {
            // Reading order: mirrored right to left.
            const forward = (event.key === Qt.Key_Right) !== (Application.layoutDirection === Qt.RightToLeft)
            navigateCategory(forward ? 1 : -1)
            event.accepted = true
        }
    }
    Keys.onReleased: function(event) {
        if (event.key === Qt.Key_Alt)
            categoryBar.altHeld = false
    }
    // Left while Alt is held - Alt+Tab, the launcher pinned open: its
    // release goes to another window, and the letters stayed underlined.
    // Back again, no Alt is held from before either.
    Window.onActiveChanged: categoryBar.altHeld = false

    // Ctrl+Tab / Ctrl+PgDown and back: the next and previous tab, as Dolphin,
    // Kate and Konsole take them - a second way beside Alt+Left/Right.
    // Shortcuts, not key handling: the search field and the grids take Tab
    // (completion, focus) before a key reaches the panel. Spelled out, not
    // StandardKey.NextChild: Plasma's platform theme maps that to Ctrl+PgDown
    // and Ctrl+], no Ctrl+Tab, and the PgDown it adds twice made the key
    // ambiguous - nothing fired (the owner's hand test).
    Shortcut {
        objectName: "nextTabShortcut"
        sequences: ["Ctrl+Tab", "Ctrl+PgDown"]
        enabled: panel.visible && (visibility.catBarVisible || panel._favoritesPaging)
        onActivated: panel.navigateCategory(1)
    }
    // Alt+Menu / Alt+Shift+F10: the current tab's menu, at the tab - the
    // menu key as the grid takes it, with the tabs' Alt (the tabs never
    // take focus). Nothing on All or the favourites: they have none.
    Shortcut {
        objectName: "tabMenuShortcut"
        sequences: ["Alt+Menu", "Alt+Shift+F10"]
        enabled: panel.visible && visibility.catBarVisible
        onActivated: panel.openCurrentTabMenu()
    }
    function openCurrentTabMenu() {
        const tab = categoryBar.tabItem(categoryBar.currentTab)
        if (tab) {
            categoryBar.scrollToSelected()
            menus.showForCategory(categoryBar.currentTab, categoryBar.categoryList, tab)
        }
    }
    Shortcut {
        objectName: "previousTabShortcut"
        sequences: ["Ctrl+Shift+Tab", "Ctrl+Shift+Backtab", "Ctrl+PgUp"]
        enabled: panel.visible && (visibility.catBarVisible || panel._favoritesPaging)
        onActivated: panel.navigateCategory(-1)
    }

    // The window both hosts show the panel in, for the padding its frame
    // leaves around it; null elsewhere (a desktop widget, the tests).
    readonly property PlasmaCore.Window _frame: Window.window as PlasmaCore.Window

    // A bar's divider, from edge to edge of the window: past the panel's
    // margin and the frame's padding (owner, 2026-12-21).
    component BarDivider: HorizontalDivider {
        required property string after
        objectName: "divider_" + after
        Layout.row: bars.rowOf(after) + 1
        Layout.fillWidth: true
        Layout.leftMargin: -panel.panelMargin - (panel._frame?.leftPadding ?? 0)
        Layout.rightMargin: -panel.panelMargin - (panel._frame?.rightPadding ?? 0)
        visible: bars.dividers.includes(after)
        opacity: look.showDividers ? 1 : 0
    }

    Component {
        id: actionStripComponent
        ActionStrip {
            objectName: "actionStrip"
            ownBar: !bars.actionsBeside
            alignment: config.actionsAlignment
            room: ownBar ? headerRow.width
                         : HeaderLogic.room(headerRow.width, headerRow.spacing, Kirigami.Units.gridUnit)
            showActionLabels: config.showActionLabels
            hideMenuButtonLabel: config.hideMenuButtonLabel
            headerActions: config.headerActions
            headerActionPositions: config.headerActionPositions
            pinned: panel.pinned
            onPinToggled: panel.pinned = !panel.pinned
            buttonsAuto: config.headerButtonsAuto
            buttonsMax: config.headerButtonsMax
            customHeaderActions: config.customHeaderActions
            commandRunner: panel.plasmoidBridge ? panel.plasmoidBridge.systemActions : null
            terminalShell: config.terminalShell
            menuButtonIcon: config.menuButtonIcon
            updateChecker: panel.updateChecker
            sessionActions: session
            onActionTriggered: panel.closeRequested()
            onLaunchTriggered: panel.afterRun(true)
            onConfigureRequested: panel.configureRequested()
            onLeaveRequested: panel.focusSearchField()
        }
    }

    // The bars and the body, each in the row its place gives it.
    GridLayout {
        id: contentLayout
        anchors.fill: parent
        anchors.margins: panel.panelMargin
        columns: 1
        rowSpacing: bars.spacing

        BarDivider { id: searchDivider; after: "search" }
        BarDivider { after: "categories" }
        BarDivider { after: "actions" }
        BarDivider { after: "apps" }

        RowLayout {
            id: headerRow
            objectName: "searchRow"
            Layout.row: bars.rowOf("search")
            // The actions before the field (#244): the row turned, the field
            // itself as the language reads.
            LayoutMirroring.enabled: (Application.layoutDirection === Qt.RightToLeft) !== (bars.actionsBeside && config.actionsBeforeSearch)
            LayoutMirroring.childrenInherit: true
            Layout.fillWidth: true
            spacing: Kirigami.Units.largeSpacing
            // Pinned, so that the field stays where it is when the actions
            // hide and the result's icon comes (SearchBarSlot.fixedHeight) —
            // implicitHeight ignores hidden children.
            Layout.preferredHeight: bars.heights.search

            SearchBar {
                id: searchBar
                objectName: "searchBar"
                LayoutMirroring.enabled: Application.layoutDirection === Qt.RightToLeft
                LayoutMirroring.childrenInherit: true
                // Hide the X while the header slot is mid-animation so it
                // doesn't appear to slide in from the right with the
                // growing field; snaps in once the layout settles.
                clearButtonEnabled: !searchBarSlot.animRunning
                // Track icon-size preference: small icons → smaller search
                // field, large icons → larger. Keeps placeholder text in
                // proportion with grid labels without a separate setting (#163).
                fontScale: panel.densityScale
                completion: panel.searchCompletion
                placeholder: config.searchPlaceholder
                commandsShown: features.searchCommands
                favoritesSwitch: panel.favoritesSwitch
                favoritesActive: panel.isFavoritesActive
                switchToAll: panel._favoritesBefore
                onFavoritesToggled: active => panel.showFavorites(active)

                // Classify the new text here: panel.isCommand is a
                // binding on the same text and may not have updated yet.
                onTextChanged: searchPipeline.setText(text, terminalCommand.isCommand(text))
                onAltLetterPressed: function(key) {
                    if (visibility.catBarVisible)
                        categoryBar.selectByMnemonic(key)
                }
                onAltNumberPressed: number => searchKeys.altNumber(number)
                onAccepted: searchKeys.accept()
                onMoveDown: searchKeys.moveDown()
                onMoveUp: searchKeys.moveUp()
                onTabPressed: searchKeys.tab()
                onBacktabPressed: {
                    if (panel.actionStrip)
                        panel.actionStrip.focusFirst()
                }
                onFavoriteKeyPressed: searchKeys.toggleFavorite()
                onMenuKeyPressed: searchKeys.openMenu()
                navigatesResults: panel.showSearchResults && searchResultsList.count > 0
                onPageUp: searchKeys.pageUp()
                onPageDown: searchKeys.pageDown()
                onHome: searchKeys.home()
                onEnd: searchKeys.end()
            }

            SearchBarSlot {
                id: searchBarSlot
                objectName: "searchBarSlot"
                Layout.alignment: Qt.AlignVCenter
                isSearching: panel.isSearching
                showSearchResults: panel.showSearchResults
                currentResultIcon: panel.currentResultIcon
                densityScale: panel.densityScale
                iconShadow: config.iconShadow
                strip: config.showActions && bars.actionsBeside ? actionStripComponent : null
            }
        }

        Loader {
            id: actionBar
            objectName: "actionBar"
            Layout.row: bars.rowOf("actions")
            Layout.fillWidth: true
            sourceComponent: config.showActions && !bars.actionsBeside ? actionStripComponent : null
            visible: bars.shown.includes("actions")
        }

        CategoryBar {
            id: categoryBar
            objectName: "categoryBar"
            Layout.row: bars.rowOf("categories")
            visible: bars.shown.includes("categories")
            // Not to be used while searching, where it only stays so that
            // the search field does.
            enabled: visibility.catBarVisible
            opacity: enabled ? 1 : 0.4
            Layout.leftMargin: Kirigami.Units.smallSpacing
            appsModel: panel.appsModel
            isFavorite: sid => !!panel.shownFavorites && favorites.isFavorite(sid)
            favoritesShown: !!panel.shownFavorites
            onCategoryMenuRequested: name => menus.showForCategory(name, categoryBar.categoryList)
            categoryDropAction: (key, sids, folderId, scope, copy) => tabEditing.dropAction(key, sids, folderId, scope, copy)
            dropOnCategory: (key, sids, folderId, scope, copy) => tabEditing.drop(key, sids, folderId, scope, copy)
            tabsMovable: tabEditing.editable
            menuGroups: tabEditing.categories
            onCategoryMoved: (name, before) => tabEditing.moveTab(name, before)
            favoritesFirst: features.startOnFavorites
            fontScale: panel.densityScale
            displayMode: config.categoryBarDisplay
            // Shown while the menu is arranged here: a category just made
            // is empty.
            hideEmptyCategories: config.hideEmptyCategories && !tabEditing.editable
            openOnHover: config.openCategoryOnHover
            // The bar shows the view state and asks to change it. Leaving
            // favourites goes through categorySelected (All or a category), so
            // the scroll/reset of the sections grid happens once there.
            favoritesActive: current.favorites
            selectedCategory: current.category
            // The sections are all of the apps already: their tabs follow
            // the scrolling instead.
            showAllTab: features.allApps
            onFavoritesToggled: function(active) {
                current.selectFavorites(active)
                searchBar.field.forceActiveFocus()
            }
            // One feature across all sorts: the view state's categoryShown
            // takes every view there (onCategoryShown above).
            onCategorySelected: function(key) {
                current.selectCategory(key)
                searchBar.field.forceActiveFocus()
            }
        }

        AnswerToEverything {
            Layout.row: bars.rowOf("apps") - 1
            queryText: searchBar.text
            resultsActive: panel.showSearchResults && !panel.isCommand
            iconSize: panel.gridIconSize
            systemActions: panel.plasmoidBridge ? panel.plasmoidBridge.systemActions : null
        }

        // The body: one view at a time fills it (the command's, the search
        // results or a grid), and it sizes the panel to the visible rows (#205).
        // Hidden when none shows, so the compact panel collapses to the header.
        Item {
            objectName: "body"
            Layout.row: bars.rowOf("apps")
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredHeight: panel.bodyHeight + bars.fullHeight - bars.shownHeight
            visible: visibility.bodyVisible

            // Built only while a command is typed.
            Loader {
                objectName: "commandView"
                anchors.fill: parent
                active: panel.isCommand
                visible: active
                sourceComponent: Item {
                    TerminalCommandView { argument: terminalCommand.argument }
                }
            }

            SearchResultsList {
                id: searchResultsList
                objectName: "searchResultsList"
                anchors.fill: parent
                visible: panel.showSearchResults
                // Its rows stay while no search shows, filled anew as one
                // starts: given its model with the first letter, it built
                // them then, 70 ms without a frame (2026-12-21).
                model: panel.searchModel
                cellStyle: look
                showShortcuts: config.showSearchShortcuts
                showIcons: config.searchShowIcons
                showActions: config.searchShowActions
                runnersBusy: !!panel.plasmoidBridge && !!panel.plasmoidBridge.runner && panel.plasmoidBridge.runner.busy
                searchField: searchBar.field
                favoritesManager: panel.shownFavorites
                plasmoidBridge: panel.plasmoidBridge
                dragSource: panel.dragSource
                onLaunched: index => launcher.launchSearchResult(index)
                onContextMenuRequested: function(index, storageId, desktopFile) {
                    // search-results has no multi-select; passing canSelect=false
                    // hides the otherwise-no-op "Add to Selection" item.
                    if (storageId)
                        menus.showForApp(storageId, desktopFile, [], false)
                }
                onRunnerContextMenuRequested: index => menus.showForRunnerResult(index)
            }

            // The category sections (Arrange apps as: Sections by category).
            CategoryGridView {
                id: categoryGridView
                anchors.fill: parent
                visible: visibility.categorySectionsVisible
                host: gridHost
                rowsModel: panel.plasmoidBridge ? panel.plasmoidBridge.categoryRowsModel : null
                editing: tabEditing
                onFolderContextRequested: path => menus.showForMenuFolder(path, false)
                // The one tested rule, as the app grid uses it; the
                // sections have no folders.
                showRecents: RecentsRow.shown({
                    enabled: features.recents,
                    // The applied search, as the app grid has it: both hide
                    // the row in the same frame.
                    searching: panel._searchApplied,
                    filtered: false,
                    recentCount: gridHost.recentApps.count,
                    insideFolder: false,
                    onFavorites: features.recentsOnFavorites,
                    favoritesActive: panel.isFavoritesActive
                })
            }

            // Arranging the system categories (docs/menu-editing.md): the
            // menu tree carries the edits in every arrangement, so the
            // setting goes to it whether or not the folders show.
            Binding {
                target: panel.plasmoidBridge ? panel.plasmoidBridge.menuTreeModel : null
                property: "allowEditing"
                value: config.arrangeSystemCategories
                when: !!panel.plasmoidBridge && !!panel.plasmoidBridge.menuTreeModel
            }

            // -- Menu folder tree (Arrange apps as: Groups by category, #201) --
            MenuFolderView {
                id: menuFolderView
                objectName: "menuFolderView"
                anchors.fill: parent
                visible: visibility.menuFolderVisible
                // Only in the category folders: elsewhere the hidden view keeps
                // no bindings on the tree.
                menuModel: panel.categoryFolders && panel.plasmoidBridge ? panel.plasmoidBridge.menuTreeModel : null
                host: gridHost
                hideEmpty: config.hideEmptyCategories && !tabEditing.editable
                // For All only: the tab the view state holds, whichever
                // arrangement it was picked in.
                showRecentApps: features.recents && current.shownCategory === ""
                recentsOnFavorites: features.recentsOnFavorites
                canPageBack: panel.canPageBack
                canPageForward: panel.canPageForward
                onPageRequested: step => panel.pageBySwipe(step)
                onFolderContextRequested: function(menuPath) { menus.showForMenuFolder(menuPath) }
                onEmptyAreaContextRequested: menus.showForMenuEmptyArea()
            }

            // -- App grid (favourites / all / category) --
            AppGridPane {
                id: appGridPane
                objectName: "appGridPane"
                anchors.fill: parent
                visible: panel.showAppGrid
                cfg: config
                host: gridHost
                // The app list only while shown, as the other views: hidden
                // behind the category sections or folders it built a grid
                // nobody saw (10-12 MB measured, 2026-12-20).
                model: panel._searchApplied || !panel.showAppGrid ? null : panel.gridModel
                favoritesActive: panel.isFavoritesActive
                showRecentApps: features.recents
                recentsOnFavorites: features.recentsOnFavorites
                canPageBack: panel.canPageBack
                canPageForward: panel.canPageForward
                onPageRequested: step => panel.pageBySwipe(step)
                onFolderContextMenuRequested: folderId => menus.showForFolder(folderId)
                onEmptyAreaContextMenuRequested: menus.showForEmptyArea()
            }
        }
    }


    LauncherActions {
        id: actions
        taskManager: panel.plasmoidBridge ? panel.plasmoidBridge.plasmoidClient : null
        desktop: panel.plasmoidBridge ? panel.plasmoidBridge.systemActions : null
    }

    SessionControl { id: session }

    PanelMenus {
        id: menus
        objectName: "panelMenus"
        anchors.fill: parent
        plasmoidBridge: panel.plasmoidBridge
        cfg: config
        launcherActions: actions
        appsModel: panel.appsModel
        searchModel: panel.searchModel
        favoritesManager: panel.shownFavorites
        appletInterface: panel.appletInterface
        inFavorites: panel.isFavoritesActive && !panel.isSearching
        selectionView: panel.activeMultiSelectView
        launcherDialogs: dialogs
        categoryEditing: tabEditing
        onOpenMenuGroupRequested: path => panel.openMenuGroup(path)
        onBulkLaunchRequested: (sids, fromFolder) => launcher.requestBulkLaunch(sids, fromFolder)
        onBulkHideRequested: sids => dialogs.confirmBulkHide(sids)
        onRenameFolderRequested: folderId => dialogs.renameFolder(folderId)
        // A file opened, a search result's action run.
        onCloseRequested: panel.afterRun(false)
    }

    // Confirmations and the folder rename.
    LauncherDialogs {
        id: dialogs
        objectName: "launcherDialogs"
        anchors.fill: parent
        favoritesGroupedModel: panel.favoritesGroupedModel
        onBulkLaunchAccepted: sids => launcher.runBulkLaunch(sids)
        onBulkHideAccepted: sids => launcher.runBulkHide(sids)
    }
}
