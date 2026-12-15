/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Icon grid view for applications with hover shake animation.
*/

pragma ComponentBehavior: Bound

import QtQuick
import QtQml.Models
import org.kde.kirigami as Kirigami
import org.kde.plasma.components as PlasmaComponents
import dev.xarbit.appgrid.models

import "../controllers"
import "../widgets"
import "../js/favoriteid.js" as FavoriteId
import "../js/gridmetrics.js" as GridMetrics
import "../js/recentsrow.js" as RecentsRow
import "../js/searchtext.js" as SearchText
import "../js/constants.js" as Const

GridView {
    id: gridView

    // The grid as a list a screen reader can name and count (review
    // 2026-12-13, Z10-DS, Z6-MI); each tile names itself.
    Accessible.role: Accessible.List
    Accessible.name: favoritesActive ? i18nd("dev.xarbit.appgrid", "Favorites")
                                     : i18nd("dev.xarbit.appgrid", "Applications")

    // The panel this grid lives in (GridHost): the models and objects it reads,
    // and where its launches and menus go.
    required property GridHost host

    // Number of columns to display. If adaptiveColumns is true, computed from width.
    property int columns: host.columns
    property bool adaptiveColumns: false
    readonly property int effectiveColumns: adaptiveColumns
        ? GridMetrics.columnsForWidth(width, GridMetrics.labelledCellWidth(
            cellStyle.iconSize, Kirigami.Units.gridUnit, Kirigami.Units.smallSpacing,
            cellStyle.fontScale, cellStyle.reduceGridSpacing), 3)
        : columns

    // How the cells draw (CellStyle). Its icon size and label scale also set
    // the cell size, so cells stay proportional across the size presets.
    readonly property CellStyle cellStyle: host.cellStyle
    PlasmaComponents.ScrollBar.vertical: OverlayScrollBar { showScrollbars: gridView.cellStyle.showScrollbars }

    // Disables Ctrl+Shift+Arrow favorite reordering (KAStats can't persist a
    // manual order while alphabetical sort is on). Injected from the boundary.
    required property bool sortFavoritesAlphabetically

    // Emitted when a shake-all-icons trigger fires (e.g. on grid open).
    signal shakeAllIcons()

    signal openFolderRequested(string folderId)
    signal folderContextMenuRequested(string folderId)
    signal emptyAreaContextMenuRequested()

    // Right-click on empty space in the folder grid → create-folder menu
    // (#18). A cell's pointer area takes the clicks on its tile (and raises
    // its own menu), so what reaches this is empty space: past the last
    // cell, and the gaps between tiles. Those gaps belong to the cells'
    // rectangles, and "no cell here" sent nothing there - neither menu
    // (QA 2026-12-14, QA10).
    TapHandler {
        acceptedButtons: Qt.RightButton
        // A finger has no buttons: without this a tap on the empty area was
        // a right click. A finger long-presses instead (below).
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad | PointerDevice.Stylus
        onTapped: eventPoint => gridView._emptyAreaMenuAt(eventPoint.scenePosition)
    }
    // The same menu on a touchscreen: a long press, as a tile's own menu
    // (QA 2026-12-15, QA15).
    TapHandler {
        id: emptyAreaLongPress
        acceptedDevices: PointerDevice.TouchScreen
        onLongPressed: gridView._emptyAreaMenuAt(emptyAreaLongPress.point.scenePosition)
    }
    // The create-folder menu, for empty space at @p scenePosition:
    // favourites-editable, and only at the top level - no nesting inside an
    // open folder (#18) - and not over the recents row above, which has its
    // own tiles and is not the grid.
    function _emptyAreaMenuAt(scenePosition) {
        if (!_groupedGrid || !groupEditable || groupedModel.canGoBack)
            return
        const header = headerItem
        if (header && header.visible && header.contains(header.mapFromItem(null, scenePosition.x, scenePosition.y)))
            return
        emptyAreaContextMenuRequested()
    }

    // The "Shuffle" hover animation's visual icon swaps; the pane sets the
    // overlay the icons fly across.
    readonly property alias shuffle: iconShuffle
    IconShuffle {
        id: iconShuffle
        grid: gridView
    }

    // Back to the just-opened state: top of the grid, nothing selected or
    // current, no shuffles.
    function resetView() {
        shuffle.clear()
        selection.clear()
        contentY = originY
        currentIndex = -1
        recentIndex = -1
    }
    // At the top, the grid stays there when the recents row above it comes
    // or goes (a cold start fills it after the first layout).
    StayAtTop {
        view: gridView
        header: gridView.headerItem
    }

    readonly property string defaultIcon: Const.DEFAULT_ICON

    // Drag-to-folder fold target (#200): the central fraction of the icon/folder
    // tile that arms an add. The cursor must land inside this inset square; the
    // rest of the cell reorders. One value so the app icon and folder tile match.
    readonly property real foldZoneInset: 0.20

    clip: true

    // Kirigami's WheelHandler event-filters the view: it replaces a bare
    // Flickable's slow built-in wheel step, and touchpads stay smooth. The
    // other views use it the same way.
    Kirigami.WheelHandler {
        target: gridView
        // A sideways scroll pages instead (PageSwipe): out of a folder, or to
        // the tab before or after.
        onWheel: wheel => {
            gridView._byPointer()
            wheel.accepted = !!gridView.pageSwipe && gridView.pageSwipe.takeWheel(wheel.pixelDelta, wheel.angleDelta)
        }
    }

    // Cache buffer: a viewport of delegates kept alive off-screen. Builds the
    // next rows ahead of the scroll so they aren't constructed on-frame (the main
    // scroll-smoothness lever now that delegates aren't recycled). The viewport
    // of slack also keeps a drag's source delegate alive through auto-scroll, so
    // the pointer grab isn't dropped.
    cacheBuffer: Math.max(height, Kirigami.Units.gridUnit * 16)
    readonly property bool labelsHidden: hideLabelsOnFavorites && favoritesActive
    cellWidth: Math.floor(width / effectiveColumns)
    cellHeight: labelsHidden
               ? cellWidth
               : GridMetrics.labelledCellHeight(cellStyle.iconSize, Kirigami.Units.gridUnit, Kirigami.Units.smallSpacing, cellStyle.fontScale)
    boundsBehavior: Flickable.StopAtBounds
    maximumFlickVelocity: Const.FLICK_MAX_VELOCITY
    flickDeceleration: Const.FLICK_DECELERATION
    keyNavigationEnabled: true
    currentIndex: -1
    highlightFollowsCurrentItem: true
    // Snapped (no slide) while _snapHighlight — used when a drill view re-selects
    // the folder just left on going back, so the highlight lands on it, not slides.
    highlightMoveDuration: (cellStyle.animateHighlight && !_snapHighlight) ? Kirigami.Units.shortDuration : 0
    property bool _snapHighlight: false
    // Set currentIndex without animating the highlight there.
    function selectSnapped(idx) {
        _snapHighlight = true
        currentIndex = idx
        Qt.callLater(function() { gridView._snapHighlight = false })
    }

    // Smooth transitions when items move during drag reorder
    move: Transition {
        NumberAnimation { properties: "x,y"; duration: Kirigami.Units.shortDuration; easing.type: Easing.OutCubic }
    }
    moveDisplaced: Transition {
        NumberAnimation { properties: "x,y"; duration: Kirigami.Units.shortDuration; easing.type: Easing.OutCubic }
    }

    // Search field to return focus to when typing text
    readonly property Item searchField: host.searchField
    // The apps model for section queries
    readonly property var appsModel: host.appsModel
    // Single source of truth for favourites (controllers/FavoritesManager):
    // the mutations, and the models read below.
    readonly property var favoritesManager: host.favoritesManager
    readonly property var sharedFavoritesModel: favoritesManager ? favoritesManager.sharedFavoritesModel : null
    // C++ grouped model (issue #18). When the grid is bound to it, favourite app
    // rows still resolve via favoriteId (like KAStats), and folder rows render a
    // FolderCell that opens on click.
    readonly property var favoritesGroupedModel: favoritesManager ? favoritesManager.favoritesGroupedModel : null
    // The grouped model this grid renders when `model` is bound to it — the
    // favourites folders (favoritesGroupedModel) or the read-only menu tree
    // (#201). Both expose the AbstractGroupedModel row API, so the delegate and
    // selection treat them identically; only mutation differs (groupEditable).
    property var groupedModel: null
    // The PageSwipe under this grid, fed its sideways scrolls; null where
    // there is none (the recents row's, the tests').
    property var pageSwipe: null
    // Favourites grouping is editable (reorder, drag-to-folder, create folder);
    // the menu tree is read-only. Gates those mutations.
    property bool groupEditable: true
    // Shared DragSource from the plasmoid root.
    readonly property DragSource dragSource: host.dragSource

    function findFavoriteRow(storageId) {
        return sharedFavoritesModel ? sharedFavoritesModel.rowOfFavoriteId(storageId) : -1
    }
    // Config toggles
    property bool showRecentApps: true
    property bool startWithFavorites: false
    property bool favoritesActive: false
    property bool hideLabelsOnFavorites: false

    // Whether the Recently Used row shows above the grid (RecentsRow.shown):
    // with the favourites or with All, never while searching, filtered or
    // inside a folder.
    readonly property bool showRecents: RecentsRow.shown({
        enabled: showRecentApps && !!appsModel,
        searching: !!appsModel && SearchText.isSearch(appsModel.searchText),
        filtered: !!appsModel && !!appsModel.filterCategory,
        recentCount: host.recentApps.count,
        insideFolder: _groupedGrid && groupedModel.canGoBack,
        startWithFavorites: startWithFavorites,
        favoritesActive: favoritesActive,
        mostUsed: !!appsModel && appsModel.sortMode === AppFilterModel.MostUsed
    })

    // Keyboard navigation index for recent items in header (-1 = not in recents)
    property int recentIndex: -1
    // The recents the cursor and selection reach: what the row shows (#216).
    readonly property int recentCount: showRecents && headerItem ? (headerItem as RecentAppsHeader).reachableCount : 0

    // -- Multi-select --
    // Multi-selection, enabled in the Favorites view (reorder/remove against
    // KAStats) and in the All / category-filtered view (drag-out + add to
    // favorites). Spans the recents row and the grid (see GridSelection).
    GridSelection {
        id: gridSelection
        active: gridView.multiSelectActive
        appsModel: gridView.appsModel
        recentApps: gridView.host.recentApps
        recentCount: gridView.recentCount
        itemCount: gridView.count
        recentIndex: gridView.recentIndex
        currentIndex: gridView.currentIndex
        gridSidAt: function(index) { return gridView._sidAt(index) }
        gridModel: gridView.model
    }
    readonly property alias selection: gridSelection

    // The grid is bound to a grouped model (favourites folders or the menu tree).
    readonly property bool _groupedGrid: !!groupedModel && model === groupedModel
    // The favourites grid: the grouped favourites, keyed by storageId.
    readonly property bool _favoritesSelect: favoritesActive && _groupedGrid
    readonly property bool _otherSelect: !favoritesActive
                                         && appsModel
                                         && model === appsModel
    // Any grouped grid is selectable too (favourites: reorder/remove; menu:
    // drag-out / add-to-favourites).
    readonly property bool multiSelectActive: _favoritesSelect || _otherSelect || _groupedGrid

    function _sidAt(idx) {
        if (!multiSelectActive || idx < 0 || idx >= count) return ""
        if (_groupedGrid) {
            // Folders aren't selectable.
            if (groupedModel.entryTypeAt(idx) === AbstractGroupedModel.Folder) return ""
            return FavoriteId.stripPrefix(groupedModel.favoriteIdAt(idx)) || ""
        }
        // Proxy-model path (All / category-filtered view): AppFilterModel
        // exposes storageId as a role; appsModel.get(idx) yields the row.
        const row = appsModel ? appsModel.get(idx) : null
        return row && row.storageId ? row.storageId : ""
    }

    function removeSelectedFromFavorites() {
        if (!_favoritesSelect || selection.selectionCount === 0 || !favoritesManager) return
        const sids = selection.sidList()
        for (let i = 0; i < sids.length; ++i)
            favoritesManager.removeFavorite(sids[i])
        selection.clear()
    }

    // Ctrl+D (#193): browser-style toggle of the selected apps, or the single
    // highlighted one when nothing is multi-selected. Works in every view (All,
    // category, recents, favourites) — `selection.sidAt` resolves the row to a
    // storageId, returning "" for folders so they're skipped. Add-all-if-any-
    // missing, else remove-all, so a mixed selection has one predictable result.
    function toggleFavoritesForSelectionOrCurrent() {
        if (!favoritesManager) return
        const sids = selection.selectionCount > 0 ? selection.sidList()
                                                  // sidAt is SelectionState's function property; qmllint does not see it.
                                                  : [selection.sidAt(selection.virtualIndex)] // qmllint disable missing-property
        _bounceSids(favoritesManager.toggleAll(sids))
        selection.clear()
    }

    // Bounce every currently-visible delegate whose app was just toggled. One
    // pass over the grid; off-screen rows return null from itemAtIndex and are
    // skipped (a removed favourite in the favourites view simply isn't there).
    function _bounceSids(sids) {
        if (!sids || sids.length === 0) return
        const want = {}
        for (const s of sids) if (s) want[s] = true
        for (let i = 0; i < count; ++i) {
            const it = itemAtIndex(i) as AppGridCell
            if (it && want[it._sid])
                it.bounceFeedback()
        }
    }

    // Drop selection whenever the favorites tab is left or the underlying
    // model changes. Keeps state scoped to the active view and prevents
    // ghost selections from re-appearing after a tab toggle.
    onFavoritesActiveChanged: selection.clear()
    onModelChanged: {
        selection.clear()
        shuffle.clear()
    }

    function launchRecentByIndex(idx) {
        if (idx >= 0 && idx < recentCount)
            host.launchRequested(host.recentApps.storageIdAt(idx))
    }

    // Launch the favourite @p sid (its bare id: an app, a jump-list action, a
    // System Settings module or a document). The launch service resolves any of
    // them and records an app launch, wherever it came from.
    function launchFavorite(sid) {
        if (sid)
            host.launchRequested(sid)
    }

    function _launchCurrent() {
        if (recentIndex >= 0) {
            launchRecentByIndex(recentIndex)
            return
        }
        if (currentIndex < 0) return
        // A grouped grid (favourites, menu tree) holds ids, not app rows: open a
        // folder, launch an entry by its id.
        if (_groupedGrid) {
            if (groupedModel.entryTypeAt(currentIndex) === AbstractGroupedModel.Folder) {
                openFolderRequested(groupedModel.folderIdAt(currentIndex))
            } else {
                launchFavorite(FavoriteId.stripPrefix(groupedModel.favoriteIdAt(currentIndex)))
            }
        } else {
            host.launchAppRequested(currentIndex)
        }
    }
    function activateCurrent() {
        selection.activate(sids => host.bulkLaunchRequested(sids), _launchCurrent)
    }
    // Whether the last input here was a key, not a pointer: a level change
    // (DrillNavigator) selects a cell only for the keyboard. Focus alone said
    // nothing - a folder takes it for Esc - and a swipe back, then a tap
    // into the folder again, left a cell selected (QA 2026-12-14, QA6).
    property bool keyboardDriven: false
    function _byKey() { keyboardDriven = true }
    function _byPointer() { keyboardDriven = false }

    Keys.onReturnPressed: { _byKey(); activateCurrent() }
    Keys.onEnterPressed: { _byKey(); activateCurrent() }

    // Enter the grid from the search field (Down / Tab): focus it and select
    // its first entry, the recents row's when it shows.
    function enterFromSearch() {
        forceActiveFocus()
        if (showRecents) {
            recentIndex = 0
            currentIndex = -1
        } else {
            currentIndex = count > 0 ? 0 : -1
        }
    }

    function _exitToSearchField() {
        recentIndex = -1
        currentIndex = -1
        if (searchField) searchField.forceActiveFocus()
    }

    GridKeyboardNav {
        id: keyNav
        searchField: gridView.searchField
        recentIndex: gridView.recentIndex
        gridIndex: gridView.currentIndex
        recentCount: gridView.recentCount
        recentFirst: gridView.headerItem ? (gridView.headerItem as RecentAppsHeader).firstVisibleIndex : 0
        gridCount: gridView.count
        columns: gridView.effectiveColumns
        mirrored: gridView.effectiveLayoutDirection === Qt.RightToLeft
        pageRows: Math.max(1, Math.floor(gridView.height / Math.max(1, gridView.cellHeight)))
        selection: gridView.selection
        selectionActive: gridView.multiSelectActive
        onCategoryNavRequested: direction => gridView.host.categoryNavRequested(direction)
        onCursorRequested: (recent, grid) => {
            gridView.currentIndex = grid
            gridView.recentIndex = recent
        }
        onExitRequested: gridView._exitToSearchField()
    }
    Keys.onUpPressed: event => { _byKey(); keyNav.handleArrow(event) }
    Keys.onDownPressed: event => { _byKey(); keyNav.handleArrow(event) }
    Keys.onLeftPressed: event => { _byKey(); keyNav.handleArrow(event) }
    Keys.onRightPressed: event => { _byKey(); keyNav.handleArrow(event) }

    // Esc clears multi-selection first. With no selection, hand off to the host
    // (e.g. the menu drill view goes back a level); if the host doesn't act, the
    // event is left unaccepted so the window Shortcut can close the launcher.
    signal escapePressed()
    Keys.onEscapePressed: function(event) {
        _byKey()
        if (selection.consumeEscape()) {
            event.accepted = true
            return
        }
        gridView.escapePressed()
    }
    // Consume Tab to prevent it from reaching the focus chain or search bar
    Keys.onTabPressed: function(event) { event.accepted = true }
    Keys.onBacktabPressed: function(event) { event.accepted = true }

    KeyboardShortcuts {
        grid: gridView
        sortFavoritesAlphabetically: gridView.sortFavoritesAlphabetically
    }

    // Bumped on newAppsChanged so each cell's isNew binding re-evaluates (a
    // launch clears the new-app badge) without a Connections object per delegate.
    property int _newAppsRevision: 0
    Connections {
        target: gridView.appsModel
        function onNewAppsChanged() { gridView._newAppsRevision++ }
    }

    Keys.onPressed: function(event) {
        _byKey()
        // Redirect typing to search bar, but not Tab or special keys
        if (event.key === Qt.Key_Tab || event.key === Qt.Key_Backtab)
            return
        if (keyNav.handleJump(event))
            return
        // The menu key or Shift+F10: the current cell's context menu, as a
        // right-click opens it (review 2026-12-13, F26-DS).
        if ((event.key === Qt.Key_Menu || (event.key === Qt.Key_F10 && event.modifiers === Qt.ShiftModifier))
                && currentIndex >= 0 && recentIndex < 0 && currentItem instanceof AppGridCell) {
            (currentItem as AppGridCell).openContextMenu()
            event.accepted = true
            return
        }
        // Space toggles the selection of the focused item, a grid cell or a
        // recent (it typed a space for a recent: review 2026-12-14, F14-GLM).
        // Caught here rather than in Keys.onSpacePressed because there's no
        // dedicated handler for it; Space's printable " " would otherwise
        // fall through to the search-bar redirect below.
        if (event.key === Qt.Key_Space && multiSelectActive && (recentIndex >= 0 || currentIndex >= 0)) {
            if (recentIndex >= 0)
                selection.toggleRecentAt(recentIndex)
            else
                selection.toggleSelectionAt(currentIndex)
            event.accepted = true
            return
        }
        if (keyNav.forwardTyping(event)) {
            currentIndex = -1
            recentIndex = -1
        }
    }

    onCurrentIndexChanged: {
        if (currentIndex >= 0) recentIndex = -1
    }

    header: RecentAppsHeader {
        width: gridView.width
        height: gridView.showRecents ? implicitHeight : 0
        visible: gridView.showRecents
        appsModel: gridView.appsModel
        recentApps: gridView.host.recentApps
        cellWidth: gridView.cellWidth
        cellHeight: gridView.cellHeight
        cellStyle: gridView.cellStyle
        chosenCount: gridView.host.recentAppsCount
        currentRecentIndex: gridView.recentIndex
        gridHasFocus: gridView.activeFocus
        favoritesActive: gridView.favoritesActive
        dragSource: gridView.dragSource
        multiSelectActive: gridView.multiSelectActive
        selectionSids: gridView.selection.selectionSids
        anchorSid: gridView.selection.selectionCount > 0 ? gridView.selection.anchorSid : ""
        multiSelectionSids: gridView.selection.selectedSids
        multiSelectionUrls: gridView.selection.selectedDesktopFileUrls()
        multiSelectionIcons: gridView.selection.selectedIconNames()
        onRecentLaunched: function(storageId) { gridView.host.launchRequested(storageId) }
        onContextMenuRequested: function(storageId, desktopFile) {
            gridView.host.appMenuRequested(storageId, desktopFile, gridView.selection.sidList())
        }
        tryModifierClick: function(recentIdx, mouse) {
            if (!gridView.selection.applyRecentClickModifiers(mouse, recentIdx)) return false
            gridView.recentIndex = recentIdx
            gridView.currentIndex = -1
            gridView.forceActiveFocus()
            return true
        }

        Connections {
            target: gridView
            function onShakeAllIcons() { (gridView.headerItem as RecentAppsHeader).shakeAll() }
        }
    }

    highlight: Item {
        GridHighlight {
            cellWidth: gridView.cellWidth
            cellHeight: gridView.cellHeight
            visible: gridView.currentIndex >= 0 && gridView.activeFocus
        }
    }

    // A folder row builds a folder cell, every other row an app cell; a
    // grouped model changes a row's kind only by a reset or a move, which
    // re-chooses (review 2026-12-14, F29-GLM). The app model has no
    // entryType: its rows take the default, the app cell.
    delegate: DelegateChooser {
        role: "entryType"
        DelegateChoice {
            roleValue: AbstractGroupedModel.Folder
            AppGridFolderCell { grid: gridView }
        }
        DelegateChoice {
            AppGridAppCell { grid: gridView }
        }
    }

    // No favourites yet: say how to add one, rather than an empty grid -
    // without the category bar the favourites are the launcher (#206). Only
    // once the store has answered, so a slow start does not flash it.
    EmptyStateMessage {
        objectName: "noFavoritesMessage"
        parent: gridView
        anchors.centerIn: parent
        width: parent.width - Kirigami.Units.gridUnit * 4
        visible: gridView.favoritesActive && gridView.count === 0
                 && !!gridView.sharedFavoritesModel && gridView.sharedFavoritesModel.enabled
                 && gridView.sharedFavoritesModel.count === 0
        iconSource: "bookmarks-symbolic"
        text: i18nd("dev.xarbit.appgrid", "No favorites yet. Search for an app and choose \"Add to Favorites\".")
    }

    FavoritesReorderArea {
        id: reorderArea
        parent: gridView
        grid: gridView
        edgeScroller: autoScroller
        // Off for a read-only grouped grid (the menu tree): no reorder / fold.
        enabled: gridView.groupEditable && gridView.sharedFavoritesModel !== null
    }

    EdgeAutoScroller {
        id: autoScroller
        flickable: gridView
        dropArea: reorderArea
    }
}
