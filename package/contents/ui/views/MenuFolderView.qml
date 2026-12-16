/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Read-only drill-down over the kmenuedit menu tree, when the apps show in
    category folders (issue #201).

    This is a thin host: the grid itself is an AppGridView bound to the menu tree
    (a grouped model), so the icon delegate, selection, drag-and-drop and the app
    context menu are exactly the regular grid's — no duplication. The menu tree is
    read-only (groupEditable: false), so reorder / drag-to-folder / create-folder
    are off. This view only adds the drill chrome (back + breadcrumb) and routes
    folder activation to enterFolder / goBack instead of the favourites overlay.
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

    // A tab before / after the shown one: a sideways swipe at the top level
    // pages there (pageRequested: -1 back, +1 forward). The panel knows the
    // tabs; inside a folder the swipe goes back out instead.
    property bool canPageBack: false
    property bool canPageForward: false
    signal pageRequested(int step)
    // Right-click on a folder → edit it in the menu editor (menuPath = kmenuedit
    // relPath, trailing slash stripped).
    signal folderContextRequested(string menuPath)

    // Drill selection + the canGoBack mirror, shared with the favourites grid.
    readonly property alias canGoBack: nav.canGoBack
    // The grid, for the panel's selection handling (Escape, the bulk dialogs).
    readonly property alias grid: menuGrid
    // The swipe up a folder level, for the panel's edges (QA8).
    readonly property alias swipe: folderSwipe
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
        menuGrid._byKey()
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

    // Swipe or two-finger scroll left to right: up a folder level, the grid
    // sliding along; at the top level, to the tab before or after.
    PageSwipe {
        id: folderSwipe
        anchors.fill: parent
        canGoBack: nav.canGoBack || root.canPageBack
        canGoForward: !nav.canGoBack && root.canPageForward
        onBackRequested: {
            if (!nav.canGoBack) {
                root.pageRequested(-1)
                return
            }
            menuGrid._byPointer()
            nav.goBack()
        }
        onForwardRequested: root.pageRequested(1)
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: Kirigami.Units.smallSpacing

        // Back + breadcrumb (read-only: the menu tree isn't editable).
        DrillBar {
            Layout.fillWidth: true
            model: root.menuModel
            editable: false
        }

        AppGridView {
            id: menuGrid
            Layout.fillWidth: true
            Layout.fillHeight: true

            model: root.menuModel
            groupedModel: root.menuModel
            pageSwipe: folderSwipe
            bottomMargin: folderHint.room
            // Taken along by a swipe back, fading and shrinking a little.
            transform: [
                Scale {
                    origin.x: menuGrid.width / 2
                    origin.y: menuGrid.height / 2
                    xScale: 1 - 0.08 * folderSwipe.progress
                    yScale: xScale
                },
                Translate { x: folderSwipe.offset }
            ]
            opacity: 1 - 0.6 * folderSwipe.progress
            groupEditable: false        // read-only: kmenuedit owns authoring
            favoritesActive: false
            showRecentApps: false
            hideLabelsOnFavorites: false

            host: root.host
            adaptiveColumns: true
            sortFavoritesAlphabetically: false

            // Esc with no selection to clear → climb out one folder level. At the
            // root canGoBack is false, so the (re-enabled) window Shortcut closes.
            onEscapePressed: nav.goBack()
            // Folder activation drills in place (not the favourites overlay).
            onOpenFolderRequested: folderId => {
                if (root.menuModel)
                    root.menuModel.enterFolder(folderId)
            }
            onFolderContextMenuRequested: folderId => root.folderContextRequested(folderId.replace(/\/$/, ""))
        }
    }

    SwipeBackHint {
        id: folderHint
        swipe: folderSwipe
        folderOpen: nav.canGoBack
        launchState: root.host.launchState
    }
}
