/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Drill-down over the kmenuedit menu tree, when the apps show in category
    folders (issue #201).

    This is a thin host: the grid itself is an AppGridView bound to the menu tree
    (a grouped model), so the icon delegate, selection, drag-and-drop and the app
    context menu are exactly the regular grid's — no duplication. Read-only by
    default (kmenuedit owns authoring); with "Arrange system categories with
    AppGrid" on, the tree is editable (menuModel.editable) and the grid's
    gestures edit the KDE menu: reorder, drag an app into a group or onto
    another to make one, a group into a group (docs/menu-editing.md, #241).
    This view only adds the drill chrome (back + breadcrumb) and routes folder
    activation to enterFolder / goBack instead of the favourites overlay.
*/

import QtQuick
import QtQuick.Layouts

import org.kde.kirigami as Kirigami

import "../controllers"
import "../widgets"

Item {
    id: root

    // MenuTreeModel: AbstractGroupedModel rows for the current path, plus
    // enterFolder / goBack / canGoBack / currentFolderName.
    property var menuModel: null
    // The panel this view lives in (GridHost), handed to its grid.
    required property GridHost host
    // Drop folders with no app anywhere in their subtree ("hide empty categories").
    property bool hideEmpty: false
    // The Recently Used row, as the app grid has it (RecentsRow.shown):
    // the panel passes it on for All only - a category's tab roots the
    // tree there, so no folder is open for the grid's own rule to see -
    // and the grid hides it in an open folder. On the favourites
    // (Features.recentsOnFavorites), never here.
    property bool showRecentApps: false
    property bool recentsOnFavorites: false

    // A tab before / after the shown one: a sideways swipe at the top level
    // pages there (pageRequested: -1 back, +1 forward). The panel knows the
    // tabs; inside a folder the swipe goes back out instead.
    property bool canPageBack: false
    property bool canPageForward: false
    signal pageRequested(int step)
    // Right-click on a folder → edit it in the menu editor (menuPath = kmenuedit
    // relPath, trailing slash stripped).
    signal folderContextRequested(string menuPath)
    // A right click / long press on the grid's empty space (editable only).
    signal emptyAreaContextRequested()

    // Drill selection + the canGoBack mirror, shared with the favourites grid.
    readonly property alias canGoBack: nav.canGoBack
    // The grid, for the panel's selection handling (Escape, the bulk dialogs).
    readonly property alias grid: menuGrid
    // The swipe up a folder level, for the panel's edges.
    readonly property alias swipe: drillHost.swipe
    // The category bar picked @p key: root the tree at its menu folder, at
    // all categories for All (""), or - a category with no folder of its own,
    // the menu-root apps' "Other" - show just those apps.
    function showCategory(key) {
        if (!menuModel)
            return
        const appsModel = host.appsModel
        const path = key !== "" && appsModel ? appsModel.categoryMenuPath(key) : ""
        if (key !== "" && path === "")
            menuModel.showRootApps()
        else
            menuModel.setRootPath(path, key !== "" && appsModel.categoryHoldsRootApps(key))
    }
    function enterFromSearch() { menuGrid.enterFromSearch() }
    function enterFromBelow() { menuGrid.enterFromBelow() }
    function activateCurrent() { menuGrid.activateCurrent() }
    // Back to the just-opened state: the tree at all categories, and the
    // navigation's memory cleared so the last folder doesn't flash on open.
    function reset() {
        showCategory("")
        nav.reset()
    }

    // Climb out one folder level (the window's Escape, from anywhere): a
    // key, so the folder left is selected.
    function goBack() {
        menuGrid.byKey()
        nav.goBack()
    }

    DrillNavigator {
        id: nav
        model: root.menuModel
        grid: menuGrid
    }

    // Push hideEmpty into the (controller-owned) model; it rebuilds its rows.
    Binding {
        target: root.menuModel
        property: "hideEmpty"
        value: root.hideEmpty
        when: !!root.menuModel
    }

    // The swipe covers the breadcrumb bar too.
    DrillGridHost {
        id: drillHost
        anchors.fill: parent
        folderOpen: nav.canGoBack
        canPageBack: root.canPageBack
        canPageForward: root.canPageForward
        launchState: root.host.launchState
        onFolderBackRequested: {
            menuGrid.byPointer()
            nav.goBack()
        }
        onPageRequested: step => root.pageRequested(step)

        ColumnLayout {
            anchors.fill: parent
            spacing: Kirigami.Units.smallSpacing

            // Back + breadcrumb. A drag dwelling on it goes up a level, so
            // an app can be taken anywhere from inside a group - another
            // group, a tab, the desktop. Not "editable": a drop on it does
            // not take an app out of the group, as it takes a favourite out
            // of its folder - moving between groups is the menu's own
            // (groupEditable, below).
            DrillBar {
                objectName: "drillBar"
                Layout.fillWidth: true
                model: root.menuModel
                onLevelClicked: menuGrid.byPointer()
                dragSource: root.host.dragSource
                editable: false
                // A drop on a crumb moves there, with the menu arranged
                // here.
                menuEditable: !!root.menuModel && root.menuModel.editable
                fromPath: menuGrid.dragFromPath
            }

            AppGridView {
                id: menuGrid
                Layout.fillWidth: true
                Layout.fillHeight: true

                model: root.menuModel
                groupedModel: root.menuModel
                pageSwipe: drillHost.swipe
                bottomMargin: drillHost.hintRoom
                // The setting, through the model: off, kmenuedit owns authoring.
                groupEditable: !!root.menuModel && root.menuModel.editable
                favoritesActive: false
                showRecentApps: root.showRecentApps
                recentsOnFavorites: root.recentsOnFavorites
                hideLabelsOnFavorites: false

                host: root.host
                adaptiveColumns: true
                sortFavoritesAlphabetically: false

                // Folder activation drills in place (not the favourites overlay).
                onOpenFolderRequested: folderId => {
                    if (root.menuModel)
                        root.menuModel.enterFolder(folderId)
                }
                onFolderContextMenuRequested: folderId => root.folderContextRequested(folderId.replace(/\/$/, ""))
                onEmptyAreaContextMenuRequested: root.emptyAreaContextRequested()

                // An open group with nothing in it - or a category tab's,
                // its own floor: shown empty on purpose, not still loading.
                // No words: what fills it depends on whether the menu is
                // arranged here, and the favourites' hint promises files
                // and links a group takes none of.
                EmptyStateMessage {
                    objectName: "emptyGroupMessage"
                    anchors.centerIn: parent
                    visible: menuGrid.count === 0 && !!root.menuModel && root.menuModel.currentPath !== ""
                    iconSource: "folder-symbolic"
                }
            }
        }
    }
}
