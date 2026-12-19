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
    // The launcher's dialogs (LauncherDialogs): a group's name, a yes before
    // a group is deleted or restored, an icon.
    property var launcherDialogs: null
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
        // Arranged in AppGrid: its edits (docs/menu-editing.md).
        const path = menuPath.endsWith("/") ? menuPath : menuPath + "/"
        const edit = _menuModel && _menuModel.editable && launcherDialogs
            ? { path: path, groups: _menuModel.groups(), own: _menuModel.isOwnGroup(path),
                deletable: _menuModel.canDeleteGroup(path) } : null
        menuMenu.popup(MenuEntries.menuFolderMenu({ appCount: _menuContext.appIds.length, canOpen: canOpen, edit: edit }, _t),
                       "menuFolder:" + menuPath)
    }

    // The empty space of the group shown, arranged in AppGrid: a new group.
    function showForMenuEmptyArea() {
        if (!_menuModel || !_menuModel.editable || !launcherDialogs)
            return
        _menuContext = { kind: "menuEmptyArea", path: _menuModel.currentPath }
        menuMenu.popup(MenuEntries.menuEmptyAreaMenu(_t), "menuEmptyArea")
    }

    // A tab of the category bar, by key, @p tabs the bar's categories in
    // order: its edits while the menu is arranged here, and kmenuedit.
    function showForCategory(key, tabs) {
        const path = appsModel ? appsModel.categoryMenuPath(key) : ""
        const pathOf = k => k && appsModel ? appsModel.categoryMenuPath(k) : ""
        const at = (tabs || []).indexOf(key)
        // Its neighbours on the bar, by their groups: Move Left / Right
        // places it beside them (MenuTreeModel::placeGroup).
        // ponytail: left is the one before in the bar's order; a
        // right-to-left bar shows it on the right - swap there if asked.
        const left = at > 0 ? pathOf(tabs[at - 1]) : ""
        const right = at >= 0 && at + 1 < tabs.length ? pathOf(tabs[at + 1]) : ""
        _menuContext = { kind: "category", key: key, path: path, left: left, right: right }
        const edit = path !== "" && _menuModel && _menuModel.editable && launcherDialogs
            ? { path: path, groups: _menuModel.groups(), own: _menuModel.isOwnGroup(path),
                deletable: _menuModel.canDeleteGroup(path), left: left !== "", right: right !== "" } : null
        menuMenu.popup(MenuEntries.categoryMenu({ categoryName: appsModel ? appsModel.categoryName(key) : key, edit: edit }, _t),
                       "category:" + key)
    }

    // The group of the tab of @p key, as the tree names it ("Games/").
    function _categoryPath(key) {
        const path = appsModel ? appsModel.categoryMenuPath(key) : ""
        return path === "" || path.endsWith("/") ? path : path + "/"
    }

    // Tabs move along the bar while the menu is arranged here.
    readonly property bool tabsMovable: !!_menuModel && _menuModel.editable
    // The tab of @p key dragged before the one of @p before ("" last).
    function moveTab(key, before) {
        const path = _categoryPath(key)
        const beside = before ? _categoryPath(before) : ""
        // A tab with no group of the menu (the root's apps) is no place.
        if (!tabsMovable || path === "" || key === before || (before && beside === ""))
            return false
        return _menuModel.placeGroup(path, beside)
    }

    // An app or a category dropped on a tab: what its menu's Move to
    // Category / Move to would do. Only while the grid shows the menu's
    // groups (from where it is shown, the open group) and the menu is
    // arranged here; not into the category it is in, nor a category into
    // itself, one inside it or where it is already.
    // @p sids the apps dragged, @p folderId a category tile dragged (or "").
    function canDropOnCategory(key, sids, folderId) {
        const path = _categoryPath(key)
        if (!menuGroupsShown || !_menuModel || !_menuModel.editable || path === "")
            return false
        if (folderId)
            return path.indexOf(folderId) !== 0 && folderId.replace(/[^/]+\/$/, "") !== path
        return (sids || []).length > 0 && _menuModel.acceptsApps(path) && _menuModel.currentPath !== path
    }
    function dropOnCategory(key, sids, folderId) {
        if (!canDropOnCategory(key, sids, folderId))
            return false
        const path = _categoryPath(key)
        return folderId ? _menuModel.moveGroup(folderId, path) !== ""
                        : _menuModel.moveApps(sids, _menuModel.currentPath, path)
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
        // A group of the menu, arranged in AppGrid (docs/menu-editing.md).
        case "editGroup": {
            const group = _group(c.path)
            launcherDialogs.editGroup(i18nd("dev.xarbit.appgrid", "Edit Category"), group ? group.name : c.path,
                                      group ? group.icon : "", _themeIcons,
                                      (name, icon) => _menuModel.editGroup(c.path, name, icon))
            break
        }
        case "sortGroup": _menuModel.sortGroup(c.path); break
        // A tab along the bar: before its left neighbour, or its right one
        // before it.
        case "moveLeft": _menuModel.placeGroup(c.path, c.left); break
        case "moveRight": _menuModel.placeGroup(c.right, c.path); break
        case "restoreGroup":
            launcherDialogs.confirm(i18nd("dev.xarbit.appgrid", "Restore \"%1\"?", _groupName(c.path)),
                            i18nd("dev.xarbit.appgrid", "Its name, icon, apps and order go back to the system's, in every launcher. Categories made inside it are removed."),
                            () => _menuModel.restoreGroup(c.path))
            break
        case "deleteGroup": {
            const count = _menuModel.appCount(c.path)
            launcherDialogs.confirm(i18nd("dev.xarbit.appgrid", "Delete \"%1\"?", _groupName(c.path)),
                            i18ndp("dev.xarbit.appgrid",
                                   "Its %1 app leaves the application menu, unless it is in another category too. It stays installed. You can bring the category back with Restore an earlier menu in the settings.",
                                   "Its %1 apps leave the application menu, unless they are in another category too. They stay installed. You can bring the category back with Restore an earlier menu in the settings.",
                                   count),
                            () => _menuModel.deleteGroup(c.path))
            break
        }
        case "newGroup":
            launcherDialogs.editGroup(i18nd("dev.xarbit.appgrid", "New Category"), "", "", _themeIcons,
                                      (name, icon) => _menuModel.createGroup(c.path, name, [], icon))
            break
        }
    }

    // The theme's icons of a kind, for a group's icon.
    function _themeIcons(context) {
        return plasmoidBridge.themeIconNames(context)
    }

    // A group of the menu ({path, name, icon, …}, MenuTreeModel::groups),
    // and the name it shows.
    function _group(path) {
        const at = path.endsWith("/") ? path : path + "/"
        return _menuModel ? _menuModel.groups().find(g => g.path === at) || null : null
    }
    function _groupName(path) {
        const group = _group(path)
        return group ? group.name : path
    }

    // The menu's own: a group moved by its "Move to" (the arg is where).
    function _runMenuWith(id, arg) {
        if (id === "moveGroup" && _menuModel)
            _menuModel.moveGroup(_menuContext.path, arg)
        else
            _runMenu(id)
    }

    // The menu tree's and the category bar's menus.
    ActionMenu {
        id: menuMenu
        objectName: "menuMenu"
        anchorItem: menus
        anchorPoint: menus._pointer
        onTriggered: (id, arg) => menus._runMenuWith(id, arg)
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
