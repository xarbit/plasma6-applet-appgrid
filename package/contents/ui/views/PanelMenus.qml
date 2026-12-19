/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The panel's right-click menus: an app's (from any view), a search result's,
    a favourites folder's, the empty favourites area's, a menu folder's (#201)
    and a category tab's. The panel says which to open; what a menu cannot do
    itself (bulk launch, the confirmations, closing) comes back as signals.
    Fills the panel to keep where the pointer last was: a menu opens there
    (#209).
*/

import QtQuick

import "../js/menuentries.js" as MenuEntries
import "../widgets"

Item {
    id: menus

    // The launcher controller (AppGridController): its models and services.
    required property var plasmoidBridge
    // The panel's ConfigCache.
    required property var cfg
    // Pin / desktop / menu-editor actions (LauncherActions).
    required property var launcherActions
    property var appsModel: null
    property var searchModel: null
    // FavoritesManager: favourites and their folders.
    property var favoritesManager: null
    readonly property var _favoritesGroupedModel: favoritesManager ? favoritesManager.favoritesGroupedModel : null
    property var appletInterface: null
    // The grid whose multi-selection the app menu's selection items change,
    // or null where there is none (search results, recents).
    property var selectionView: null

    signal bulkLaunchRequested(var sids, bool fromFolder)
    signal bulkHideRequested(var sids)
    signal renameFolderRequested(string folderId)
    signal closeRequested()

    readonly property var _menuModel: plasmoidBridge ? plasmoidBridge.menuTreeModel : null
    // The menu's groups are the grid shown ("Groups by category"): an app's
    // menu there moves and copies it between them.
    property bool menuGroupsShown: false
    // "Also In": the host opens the menu's group at @p path.
    signal openMenuGroupRequested(string path)

    // Where the panel was last pressed - a right click, a long press, a
    // touch. Only a PointHandler: it watches without taking the press. A
    // HoverHandler here, above the grid, would take the hover from every
    // cell (no highlight, no hover animation, a pressed cell left marked).
    property point _pointer: Qt.point(width / 2, height / 2)

    PointHandler {
        acceptedButtons: Qt.AllButtons
        onPointChanged: if (active) menus._pointer = point.position
    }

    function showForApp(storageId, desktopFile, selectedSids, canSelect = true, fromRecents = false) {
        // From a group of the menu being arranged: the one it is in, shown.
        const tree = _menuModel
        appMenu.menuFrom = menuGroupsShown && !fromRecents && tree && tree.editable
                && tree.placesOf(storageId).indexOf(tree.currentPath) >= 0 ? tree.currentPath : null
        appMenu.showForApp(storageId, desktopFile, selectedSids, canSelect, fromRecents)
    }

    // A row of the search results that a KRunner runner gave, by its row
    // in the unified search model.
    function showForRunnerResult(index) {
        const item = searchModel ? searchModel.get(index) : null
        if (!item)
            return
        // The runner takes its own row (sourceIndex), not the unified one.
        appMenu.showForRunner(item.sourceIndex, searchModel.runnerActions(index),
                              plasmoidBridge.runner.favoriteId(item.sourceIndex))
    }

    function showForFolder(folderId) { appMenu.showForFolder(folderId) }
    function showForEmptyArea() { appMenu.showForEmptyArea() }

    // A menu-tree folder (#201): open it, launch the apps directly in it (not
    // its subfolders'), or edit it in kmenuedit, as the category bar offers.
    // @p canOpen false: shown where the folder cannot open (a sub-header of
    // the category sections).
    function showForMenuFolder(menuPath, canOpen = true) {
        _menuContext = { kind: "menuFolder", path: menuPath,
                         appIds: _menuModel ? _menuModel.folderAppIds(menuPath) : [] }
        menuMenu.popup(MenuEntries.menuFolderMenu({ appCount: _menuContext.appIds.length, canOpen: canOpen }, _t), "menuFolder:" + menuPath)
    }

    // A category tab, by key: edit it, or the whole menu, in kmenuedit.
    function showForCategory(key) {
        _menuContext = { kind: "category", key: key }
        menuMenu.popup(MenuEntries.categoryMenu({ categoryName: appsModel ? appsModel.categoryName(key) : key }, _t), "category:" + key)
    }

    function close() {
        appMenu.close()
        menuMenu.close()
    }

    // i18ndc too: a word alone in a menu needs its context (review
    // 2026-12-14, F17-GLM).
    readonly property var _t: ({ i18ndc: i18ndc, i18ndcp: i18ndcp })
    property var _menuContext: ({})

    function _runMenu(id) {
        const c = _menuContext
        switch (id) {
        case "openFolder": if (_menuModel) _menuModel.enterFolder(c.path); break
        case "launchAll": bulkLaunchRequested(c.appIds, true); break
        case "editMenu": launcherActions.editMenuItem(c.kind === "menuFolder" ? c.path : ""); break
        case "editCategory": launcherActions.editMenuItem(appsModel ? appsModel.categoryMenuPath(c.key) : ""); break
        }
    }

    // The menu tree's and the category bar's menus.
    ActionMenu {
        id: menuMenu
        objectName: "menuMenu"
        anchorItem: menus
        anchorPoint: menus._pointer
        onTriggered: id => menus._runMenu(id)
    }

    AppContextMenu {
        id: appMenu
        objectName: "appMenu"
        anchorItem: menus
        anchorPoint: menus._pointer
        appsModel: menus.appsModel
        // The folders too, so "Add to Folder" works for a favourite right-clicked
        // anywhere (grid, search) — not only on the favourites tab.
        favoritesManager: menus.favoritesManager
        foldersEnabled: menus.cfg.favoriteFoldersEnabled
        enableActivities: menus.cfg.enableActivities
        appletInterface: menus.appletInterface
        onOpenFolderRequested: folderId => { if (menus._favoritesGroupedModel) menus._favoritesGroupedModel.enterFolder(folderId) }
        onRenameFolderRequested: folderId => menus.renameFolderRequested(folderId)
        menuTree: menus._menuModel
        onOpenMenuGroupRequested: path => menus.openMenuGroupRequested(path)
        onFolderLaunchRequested: sids => menus.bulkLaunchRequested(sids, true)

        launcherActions: menus.launcherActions
        launchService: menus.plasmoidBridge ? menus.plasmoidBridge.launchService : null
        appUsage: menus.plasmoidBridge ? menus.plasmoidBridge.appUsage : null
        systemActions: menus.plasmoidBridge ? menus.plasmoidBridge.systemActions : null
        runner: menus.plasmoidBridge ? menus.plasmoidBridge.runner : null
        onCloseRequested: menus.closeRequested()

        onBulkLaunchRequested: sids => menus.bulkLaunchRequested(sids, false)
        onBulkHideRequested: function(sids) {
            if (sids && sids.length > 0)
                menus.bulkHideRequested(sids)
        }
        // The selection items act on the grid that owns the selection; where
        // there is none they do nothing.
        onToggleSelectionRequested: function(sid) {
            if (menus.selectionView && sid)
                menus.selectionView.selection.toggleSelectionBySid(sid)
        }
        onClearSelectionRequested: {
            if (menus.selectionView)
                menus.selectionView.selection.clear()
        }
    }
}
