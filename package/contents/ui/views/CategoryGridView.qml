/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Scrollable grid view that groups applications by category.
    Each category has a label header and rows of app icons, separated by a
    divider. The rows come from CategoryRowsModel. Supports keyboard
    navigation across all categories via a flat index.
*/

pragma ComponentBehavior: Bound

import QtQuick
import org.kde.kirigami as Kirigami
import org.kde.plasma.components as PlasmaComponents

import "../controllers"
import "../widgets"
import "../js/categorytabs.js" as CategoryTabs
import "../js/gridmetrics.js" as GridMetrics
import "../js/constants.js" as Const

ListView {
    id: categoryGrid
    objectName: "categoryGridView"

    // A list of the categories' apps for a screen reader.
    Accessible.role: Accessible.List
    Accessible.name: i18nd("dev.xarbit.appgrid", "Applications by category")

    clip: true

    Kirigami.WheelHandler { target: categoryGrid }

    // The panel this grid lives in (GridHost): the models and objects it reads,
    // and where its launches and menus go.
    required property GridHost host
    readonly property var appsModel: categoryGrid.host.appsModel
    // CategoryRowsModel from the controller: the apps grouped by category, as
    // rows. null leaves the view empty (e.g. tests without the C++ plugin).
    property var rowsModel: null
    // The tabs' edits (CategoryEditing): an app dragged along the sections
    // is reordered or moved in the menu while it is arranged here.
    property var editing: null
    // Columns of app cells per row, as many as the cells' width fits - as
    // the flat grid's (AppGridView.adaptiveColumns): a wider popup gave
    // wider cells, not more of them. The cells take the view's width.
    readonly property int columns: GridMetrics.columnsForWidth(width, GridMetrics.labelledCellWidth(
        cellStyle.iconSize, Kirigami.Units.gridUnit, Kirigami.Units.smallSpacing,
        cellStyle.fontScale, cellStyle.reduceGridSpacing), 3)
    readonly property real cellWidth: Math.floor(width / columns)
    readonly property real cellHeight: GridMetrics.labelledCellHeight(cellStyle.iconSize,
        Kirigami.Units.gridUnit, Kirigami.Units.smallSpacing, cellStyle.fontScale)
    // How the cells draw (CellStyle).
    readonly property CellStyle cellStyle: categoryGrid.host.cellStyle
    PlasmaComponents.ScrollBar.vertical: OverlayScrollBar { showScrollbars: categoryGrid.cellStyle.showScrollbars }
    property bool showRecents: false
    readonly property Item searchField: categoryGrid.host.searchField
    // Shared with AppGridView so drag-out targets work from this view too.
    readonly property DragSource dragSource: categoryGrid.host.dragSource

    model: rowsModel
    // Rows pushed on by rows made or gone (an app dragged into a new row):
    // as the grids' tiles move.
    displaced: TileMove {}
    // Every row is made, so the list knows where each one is: its rows
    // differ in height (headers, sub-headers, rows of apps), and a list
    // that makes only the rows near the view places the others from
    // guesses, corrected as they are made - scrolled fast with the wheel,
    // the recently used row above them jumped into view and out again.
    // The rows far from the view are empty frames; only those near it
    // hold their apps (rowItem.near).
    cacheBuffer: 1000000
    boundsBehavior: Flickable.StopAtBounds
    maximumFlickVelocity: Const.FLICK_MAX_VELOCITY
    flickDeceleration: Const.FLICK_DECELERATION
    focus: true

    // A subfolder's menu, for the menu editor (@p path without its slash).
    signal folderContextRequested(string path)

    // The category of the section at the top, which the category bar marks
    // as the list scrolls: the first one at the top (the recents above it),
    // the last one at the end - a short last section never reaches the top.
    // A category a tab jumped to stays it while its header is in view, also
    // at the end of the list.
    readonly property string topCategory: {
        if (!rowsModel || count === 0)
            return ""
        if (_jumpKey !== "" && _headerInView(_jumpKey))
            return _jumpKey
        if (atYEnd && contentY > originY)
            return rowsModel.categoryAt(count - 1)
        // Above the first row (the recents): the first category.
        return rowsModel.categoryAt(Math.max(0, indexAt(width / 2, contentY + 1)))
    }
    // The category a tab jumped to, until its header leaves the view.
    property string _jumpKey: ""
    function _headerInView(key) {
        const row = rowsModel ? rowsModel.rowForCategory(key) : -1
        const item = row >= 0 ? itemAtIndex(row) : null
        return !!item && item.y + item.height > contentY && item.y < contentY + height
    }
    onContentYChanged: if (_jumpKey !== "" && !_headerInView(_jumpKey)) _jumpKey = ""

    // The model groups only while the view is shown, and lays the rows out
    // for the column count.
    Binding {
        target: categoryGrid.rowsModel
        property: "active"
        value: categoryGrid.visible
        when: categoryGrid.rowsModel !== null
    }
    Binding {
        target: categoryGrid.rowsModel
        property: "columns"
        value: categoryGrid.itemsPerRow
        when: categoryGrid.rowsModel !== null
    }

    // -- Keyboard navigation --

    // Navigation runs on a flat app index across all categories in order;
    // the model maps it to an app and a row.
    readonly property int itemCount: rowsModel ? rowsModel.itemCount : 0

    property int appIndex: -1
    property int recentIndex: -1
    readonly property int itemsPerRow: GridMetrics.columnsForWidth(width, cellWidth, 1)
    // The recents the cursor and selection reach: what the row shows (#216).
    readonly property int recentCount: showRecents && headerItem ? (headerItem as RecentAppsHeader).reachableCount : 0

    // -- Multi-select --
    // Always active in this view (no favorites/non-favorites split): the
    // user can select any visible app and drag it out, or drag a multi-
    // selection onto the Favorites tab to batch-add. Spans the recents row
    // and the flat category grid (see GridSelection).
    readonly property bool multiSelectActive: itemCount > 0
    GridSelection {
        id: gridSelection
        active: categoryGrid.multiSelectActive
        appsModel: categoryGrid.appsModel
        recentApps: categoryGrid.host.recentApps
        recentCount: categoryGrid.recentCount
        itemCount: categoryGrid.itemCount
        recentIndex: categoryGrid.recentIndex
        currentIndex: categoryGrid.appIndex
        gridSidAt: function(index) { return categoryGrid.rowsModel ? categoryGrid.rowsModel.storageIdAt(index) : "" }
        gridModel: categoryGrid.rowsModel
    }
    readonly property alias selection: gridSelection

    // The launcher closing: to the top, there still when it opens
    // (StayAtTop.pin, settle).
    function pinTop() { stayAtTop.pin() }
    function settleTop() { stayAtTop.settle() }

    // Reset to a clean, unselected, scrolled-to-top state. Used after
    // search/filter changes and before re-showing the panel.
    function resetView() {
        _jumpKey = ""
        positionViewAtBeginning()
        selection.clear()
        appIndex = -1
        recentIndex = -1
    }
    // At the top, the list stays there when the recents row above it comes
    // or goes (a cold start fills it after the first layout).
    StayAtTop {
        id: stayAtTop
        view: categoryGrid
        header: categoryGrid.headerItem
    }

    // Clear selection whenever the grouped model is rebuilt (search, category
    // pick) so the user doesn't carry ghost selections across filter changes.
    Connections {
        target: categoryGrid.rowsModel
        function onSectionsChanged() { categoryGrid.selection.clear() }
    }

    // Bumped on newAppsChanged so each cell's isNew binding re-evaluates
    // without a Connections object per delegate.
    property int newAppsRevision: 0
    Connections {
        target: categoryGrid.appsModel
        function onNewAppsChanged() { categoryGrid.newAppsRevision++ }
    }

    SelectionShortcuts {
        grid: categoryGrid
        selection: gridSelection
        count: categoryGrid.itemCount
    }

    function selectFirst() {
        if (showRecents && recentCount > 0) {
            recentIndex = 0
            appIndex = -1
        } else {
            appIndex = itemCount > 0 ? 0 : -1
            recentIndex = -1
        }
        positionViewAtBeginning()
    }

    function ensureVisible() {
        if (appIndex < 0 || !rowsModel) return
        var row = rowsModel.rowForFlatIndex(appIndex)
        if (row >= 0)
            positionViewAtIndex(row, ListView.Contain)
    }

    // The category bar picked @p key: scroll to its section, or back to the
    // top for All ("").
    function showCategory(key) {
        if (key !== "")
            Qt.callLater(function() { categoryGrid.scrollToCategory(key) })
        else
            resetView()
    }

    // Enter the grid from the search field (Down / Tab): focus it, keeping
    // the cursor where it was if it has one.
    function enterFromSearch() {
        forceActiveFocus()
        if (appIndex < 0)
            selectFirst()
        else
            ensureVisible()
    }

    // Enter it from a search field below (Up): the first cell of the lowest
    // row of apps in view.
    function enterFromBelow() {
        const foot = contentY + height
        const lowest = indexAt(width / 2, foot - 1)
        for (let row = lowest < 0 ? count - 1 : lowest; row >= 0; --row) {
            const item = itemAtIndex(row)
            if (!item || item.y < contentY)
                break
            const first = rowsModel.firstAppOfRow(row)
            if (first >= 0 && item.y + item.height <= foot + 1) {
                forceActiveFocus()
                recentIndex = -1
                appIndex = first
                return
            }
        }
        enterFromSearch()
    }

    function _exitToSearchField() {
        recentIndex = -1
        appIndex = -1
        if (searchField) searchField.forceActiveFocus()
    }

    GridKeyboardNav {
        id: keyNav
        searchField: categoryGrid.searchField
        fieldBelow: categoryGrid.host.fieldBelow
        recentIndex: categoryGrid.recentIndex
        gridIndex: categoryGrid.appIndex
        recentCount: categoryGrid.recentCount
        recentFirst: categoryGrid.headerItem ? (categoryGrid.headerItem as RecentAppsHeader).firstVisibleIndex : 0
        gridCount: categoryGrid.itemCount
        columns: categoryGrid.itemsPerRow
        mirrored: categoryGrid.effectiveLayoutDirection === Qt.RightToLeft
        pageRows: Math.max(1, Math.floor(categoryGrid.height / Math.max(1, categoryGrid.cellHeight)))
        // Each category starts a new row: move by the real rows.
        verticalTarget: (index, down) => categoryGrid.rowsModel ? categoryGrid.rowsModel.verticalTarget(index, down) : -1
        selection: categoryGrid.selection
        selectionActive: categoryGrid.multiSelectActive
        onCategoryNavRequested: direction => categoryGrid.host.categoryNavRequested(direction)
        onCursorRequested: (recent, grid) => {
            categoryGrid.recentIndex = recent
            categoryGrid.appIndex = grid
            if (grid >= 0)
                categoryGrid.ensureVisible()
            else
                categoryGrid.positionViewAtBeginning()
        }
        onExitRequested: categoryGrid._exitToSearchField()
    }
    Keys.onUpPressed: event => keyNav.handleArrow(event)
    Keys.onDownPressed: event => keyNav.handleArrow(event)
    Keys.onLeftPressed: event => keyNav.handleArrow(event)
    Keys.onRightPressed: event => keyNav.handleArrow(event)
    function _launchCurrent() {
        // Only a cursor that is shown: a category picked in the bar moves it
        // (for Down from the search field) with focus left in the field, and
        // Enter there launched an app nothing marked. The All grid has no cursor until it is entered.
        if (!activeFocus)
            return
        if (recentIndex >= 0 && recentIndex < recentCount && appsModel)
            categoryGrid.host.launchRequested(categoryGrid.host.recentApps.storageIdAt(recentIndex))
        else if (appIndex >= 0 && appIndex < itemCount)
            categoryGrid.host.launchAppRequested(rowsModel.proxyIndexAt(appIndex))
    }
    // The menu path the app at @p flatIndex is shown under: its
    // sub-section's folder, else its section's category's - null for a
    // category that is no group of the menu.
    function menuScopeAt(flatIndex) {
        const folder = rowsModel ? rowsModel.folderAt(flatIndex) : ""
        if (folder)
            return folder
        const category = rowsModel ? rowsModel.categoryAt(rowsModel.rowForFlatIndex(flatIndex)) : ""
        const path = category && appsModel ? CategoryTabs.groupPath(appsModel.categoryMenuPath(category)) : ""
        return path || null
    }

    // The highlighted recent's or app's context menu, as a right click opens
    // it: the menu key.
    function _openCurrentMenu() {
        if (recentIndex >= 0)
            return !!headerItem && (headerItem as RecentAppsHeader).openMenuAt(recentIndex, categoryGrid.host)
        if (appIndex < 0 || appIndex >= itemCount || !rowsModel)
            return false
        const app = rowsModel.appAt(appIndex)
        const at = _shownAt[app.storageId]
        if (at)
            categoryGrid.host.menuAnchorRequested(contentItem, at.x, at.y + cellHeight)
        categoryGrid.host.appMenuRequested(app.storageId, app.desktopFile, categoryGrid.selection.sidList(), false, menuScopeAt(appIndex))
        return true
    }
    function activateCurrent() {
        selection.activate(sids => categoryGrid.host.bulkLaunchRequested(sids), _launchCurrent)
    }
    Keys.onReturnPressed: activateCurrent()
    Keys.onEnterPressed: activateCurrent()
    Keys.onTabPressed: function(event) { event.accepted = true }
    Keys.onBacktabPressed: function(event) { event.accepted = true }
    Keys.onPressed: function(event) {
        if (keyNav.handleKey(event, _openCurrentMenu)) {
            appIndex = -1
            recentIndex = -1
        }
    }

    function scrollToCategory(key) {
        if (!rowsModel) return
        var row = rowsModel.rowForCategory(key)
        if (row < 0) return
        positionViewAtIndex(row, ListView.Beginning)
        _jumpKey = key
        appIndex = rowsModel.flatIndexOfCategory(key)
        recentIndex = -1
    }


    // -- Content --

    // Recently used section at the top
    header: RecentAppsHeader {
        id: catRecentHeader
        width: categoryGrid.width
        height: categoryGrid.showRecents ? implicitHeight : 0
        visible: categoryGrid.showRecents
        appsModel: categoryGrid.appsModel
        recentApps: categoryGrid.host.recentApps
        cellWidth: categoryGrid.cellWidth
        cellHeight: categoryGrid.cellHeight
        cellStyle: categoryGrid.cellStyle
        chosenCount: categoryGrid.host.recentAppsCount
        currentRecentIndex: categoryGrid.recentIndex
        gridHasFocus: categoryGrid.activeFocus
        favoritesActive: false
        hideBottomLabel: true
        dragSource: categoryGrid.dragSource
        multiSelectActive: categoryGrid.multiSelectActive
        selectionSids: categoryGrid.selection.selectionSids
        anchorSid: categoryGrid.selection.selectionCount > 0 ? categoryGrid.selection.anchorSid : ""
        multiSelectionSids: categoryGrid.selection.selectedSids
        multiSelectionUrls: categoryGrid.selection.selectedUrls
        multiSelectionIcons: categoryGrid.selection.selectedIcons
        onRecentLaunched: function(storageId) { categoryGrid.host.launchRequested(storageId) }
        onContextMenuRequested: function(storageId, desktopFile) {
            categoryGrid.host.appMenuRequested(storageId, desktopFile, categoryGrid.selection.sidList(), true, undefined)
        }
        tryModifierClick: function(recentIdx, mouse) {
            if (!categoryGrid.selection.applyRecentClickModifiers(mouse, recentIdx)) return false
            categoryGrid.recentIndex = recentIdx
            categoryGrid.appIndex = -1
            categoryGrid.forceActiveFocus()
            return true
        }
    }

    // One row: a category header (with the divider closing the previous
    // category), a subfolder's sub-header, or up to itemsPerRow app cells.
    // Where each app was last shown (contentItem coordinates), by storage
    // id. While an app is dragged along, the cells near the view stay and
    // their apps change, so a cell taking another app slides it in from
    // there - the grids' TileMove, which moves their tiles themselves.
    property var _shownAt: ({})
    readonly property bool _dragging: !!dragSource && dragSource.isDragInFlight

    delegate: Item {
        id: rowItem

        required property int index
        // Within a screen of the view, once the list has placed it (a row
        // is made at y 0, then moved): the row holds its apps.
        readonly property bool _inRange: (index === 0 || y > 0)
                                         && y + height > categoryGrid.contentY - categoryGrid.height
                                         && y < categoryGrid.contentY + 2 * categoryGrid.height
        // While an app is dragged, a row keeps its cells: the dragged one
        // is the drag's source.
        property bool near: false
        on_InRangeChanged: if (_inRange || !categoryGrid._dragging) near = _inRange
        Connections {
            target: categoryGrid.dragSource
            function onIsDragInFlightChanged() {
                if (!categoryGrid._dragging)
                    rowItem.near = rowItem._inRange
            }
        }

        required property bool isHeader
        required property bool isSubheader
        required property string category
        required property string title
        required property string folder
        required property int section
        required property int firstIndex
        required property int cells

        width: ListView.view.width
        height: isHeader ? headerLoader.implicitHeight
              : isSubheader ? subheaderLoader.implicitHeight
              : categoryGrid.cellHeight

        // Every row is made (cacheBuffer): each makes only what its kind
        // shows.
        Loader {
            id: headerLoader
            width: parent.width
            active: rowItem.isHeader
            sourceComponent: Column {
                Item {
                    width: 1
                    height: Kirigami.Units.smallSpacing
                    visible: rowItem.section > 0
                }
                HorizontalDivider {
                    width: parent.width
                    visible: rowItem.section > 0
                    opacity: categoryGrid.cellStyle.showDividers ? 1 : 0
                }
                SectionLabel {
                    leftPadding: Kirigami.Units.largeSpacing
                    topPadding: (rowItem.section > 0 || categoryGrid.showRecents) ? Kirigami.Units.largeSpacing : 0
                    bottomPadding: Kirigami.Units.smallSpacing
                    text: categoryGrid.appsModel ? categoryGrid.appsModel.categoryName(rowItem.category) : rowItem.category
                }
            }
        }

        // A subfolder's name, quieter than the category's, and a line; its
        // menu, as a folder's in the folder view: right-click, or a long
        // press on touch.
        Loader {
            id: subheaderLoader
            width: parent.width
            active: rowItem.isSubheader
            sourceComponent: Item {
                implicitHeight: subheader.implicitHeight

                MouseArea {
                    anchors.fill: parent
                    acceptedButtons: Qt.LeftButton | Qt.RightButton
                    onClicked: mouse => {
                        if (mouse.button === Qt.RightButton)
                            categoryGrid.folderContextRequested(rowItem.folder.replace(/\/$/, ""))
                    }
                    onPressAndHold: categoryGrid.folderContextRequested(rowItem.folder.replace(/\/$/, ""))
                }

                Row {
                    id: subheader
                    width: parent.width
                    leftPadding: Kirigami.Units.largeSpacing
                    rightPadding: Kirigami.Units.largeSpacing
                    topPadding: Kirigami.Units.smallSpacing
                    bottomPadding: Kirigami.Units.smallSpacing
                    spacing: Kirigami.Units.smallSpacing

                    PlasmaComponents.Label {
                        id: subheaderLabel
                        // Folder names come from menu files: never markup.
                        textFormat: Text.PlainText
                        text: rowItem.title
                        font: Kirigami.Theme.smallFont
                        opacity: Const.SECONDARY_TEXT_OPACITY
                        Accessible.role: Accessible.Heading
                    }
                    HorizontalDivider {
                        anchors.verticalCenter: subheaderLabel.verticalCenter
                        width: Math.max(0, subheader.width - subheaderLabel.width - subheader.spacing - subheader.leftPadding - subheader.rightPadding)
                        opacity: categoryGrid.cellStyle.showDividers ? 1 : 0
                    }
                }
            }
        }

        Row {
            visible: !rowItem.isHeader && !rowItem.isSubheader

            Repeater {
                model: rowItem.isHeader || rowItem.isSubheader || !rowItem.near ? 0 : categoryGrid.itemsPerRow

                delegate: Item {
                    id: cell

                    required property int index
                    // The app in this cell (AppFields::Item); a short last row
                    // leaves the rest empty.
                    readonly property var app: {
                        const rows = categoryGrid.rowsModel
                        if (cell.index >= rowItem.cells || !rows)
                            return undefined
                        // Read again when another app may be here (a drag
                        // along the sections): appAt() is not watched.
                        void rows.revision
                        return rows.appAt(cell.flatIndex)
                    }
                    readonly property var appData: app || ({})
                    readonly property int flatIndex: rowItem.firstIndex + cell.index

                    // Another app here while one is dragged along: slid in
                    // from where it was (_shownAt).
                    readonly property string _sid: appData.storageId || ""
                    function _here() {
                        return Qt.point(rowItem.x + cell.x, rowItem.y + cell.y)
                    }
                    function _remember() {
                        if (_sid)
                            categoryGrid._shownAt[_sid] = _here()
                    }
                    on_SidChanged: {
                        const was = _sid ? categoryGrid._shownAt[_sid] : undefined
                        const now = _here()
                        if (was && categoryGrid.rowsModel && categoryGrid.rowsModel.dragging
                                && (was.x !== now.x || was.y !== now.y)) {
                            slideIn.stop()
                            slide.x = was.x - now.x
                            slide.y = was.y - now.y
                            slideIn.start()
                        }
                        _remember()
                    }
                    Component.onCompleted: _remember()
                    // Placed by the Row after it was made.
                    onXChanged: _remember()
                    Connections {
                        target: rowItem
                        function onYChanged() { cell._remember() }
                    }
                    transform: Translate { id: slide }
                    ParallelAnimation {
                        id: slideIn
                        NumberAnimation { target: slide; property: "x"; to: 0; duration: Kirigami.Units.shortDuration; easing.type: Easing.OutCubic }
                        NumberAnimation { target: slide; property: "y"; to: 0; duration: Kirigami.Units.shortDuration; easing.type: Easing.OutCubic }
                    }

                    width: categoryGrid.cellWidth
                    height: categoryGrid.cellHeight
                    visible: app !== undefined
                    // Under the keyboard cursor: drawn, and said.
                    readonly property bool keyboardCurrent: categoryGrid.activeFocus && categoryGrid.appIndex === cell.flatIndex

                    GridHighlight {
                        cellWidth: categoryGrid.cellWidth
                        cellHeight: categoryGrid.cellHeight
                        visible: cell.keyboardCurrent
                    }

                    AppCell {
                        id: catIconDelegate
                        anchors.fill: parent
                        view: categoryGrid
                        cellIndex: cell.flatIndex
                        keyboardCurrent: cell.keyboardCurrent
                        appName: cell.appData.name || ""
                        appIcon: cell.appData.iconName || Const.DEFAULT_ICON
                        appComment: cell.appData.comment || ""
                        installSource: cell.appData.installSource || ""
                        storageId: cell.appData.storageId || ""
                        desktopFile: cell.appData.desktopFile || ""
                        menuScope: categoryGrid.menuScopeAt(cell.flatIndex)

                        onClicked: function(mouse) {
                            const sid = cell.appData.storageId || ""
                            if (mouse.button === Qt.RightButton) {
                                // Selection persists — menu shows
                                // "Add to selection" / "Remove from
                                // selection" based on popup item.
                                categoryGrid.host.appMenuRequested(sid, cell.appData.desktopFile || "", categoryGrid.selection.sidList(), false,
                                                                   categoryGrid.menuScopeAt(cell.flatIndex))
                                return
                            }
                            if (categoryGrid.multiSelectActive) {
                                categoryGrid.appIndex = cell.flatIndex
                                if (categoryGrid.selection.applyClickModifiers(mouse, cell.flatIndex)) return
                            }
                            categoryGrid.selection.clear()
                            categoryGrid.host.launchAppRequested(cell.appData.proxyIndex)
                        }
                    }
                }
            }
        }
    }

    // An app dragged along the sections, live (#241).
    SectionsReorderArea {
        objectName: "sectionsReorderArea"
        parent: categoryGrid
        view: categoryGrid
        editing: categoryGrid.editing
    }
}
