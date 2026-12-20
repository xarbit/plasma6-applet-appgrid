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
    // The category tabs' edits (CategoryEditing): a tab's menu offers them.
    property var categoryEditing: null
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

    // Where the flat grid's apps are, in the menu: the selected tab's
    // category ("" for All), null where the grid is no list of the menu's
    // apps (the favourites). Bound by the host.
    property var flatScope: null

    // @p scope: the menu path the app was shown under - a section's or
    // sub-section's (the category sections); undefined: the flat grid's.
    function showForApp(storageId, desktopFile, selectedSids, canSelect = true, fromRecents = false, scope = undefined) {
        const sids = (selectedSids || []).length >= 2 && selectedSids.indexOf(storageId) >= 0 ? selectedSids : [storageId]
        const origin = fromRecents ? { edits: false, from: null } : _menuOrigin(sids, scope === undefined ? flatScope : scope)
        appMenu.menuEdits = origin.edits
        appMenu.menuFrom = origin.from
        appMenu.showForApp(storageId, desktopFile, selectedSids, canSelect, fromRecents)
    }

    // The menu's edits for the apps @p sids shown under @p scope, while the
    // menu is arranged here (docs/menu-editing.md): { edits, from } - from
    // the category they are all in, or null: in several there, or not all
    // in one (then they are added, not moved). The menu's groups shown: the
    // group open, as they are in it.
    function _menuOrigin(sids, scope) {
        const tree = _menuModel
        if (!tree || !tree.editable)
            return { edits: false, from: null }
        if (menuGroupsShown) {
            const inIt = sids.every(sid => tree.placesOf(sid).indexOf(tree.currentPath) >= 0)
            return { edits: inIt, from: inIt ? tree.currentPath : null }
        }
        if (scope === null || scope === undefined)
            return { edits: false, from: null }
        let from = undefined
        for (const sid of sids) {
            const under = tree.placesOf(sid).filter(p => p.indexOf(scope) === 0)
            if (under.length !== 1 || (from !== undefined && from !== under[0]))
                return { edits: true, from: null }
            from = under[0]
        }
        return { edits: true, from: from }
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
    // order: its edits while the menu is arranged here (categoryEditing),
    // and kmenuedit.
    function showForCategory(key, tabs) {
        const editing = categoryEditing
        const path = editing ? editing.groupOf(key) : ""
        const around = editing ? editing.neighbours(key, tabs) : { left: "", right: "" }
        _menuContext = { kind: "category", key: key, path: path, tabs: tabs || [] }
        const edit = path !== "" && editing.editable && launcherDialogs
            ? { path: path, groups: _menuModel.groups(), own: _menuModel.isOwnGroup(path),
                deletable: _menuModel.canDeleteGroup(path), left: around.left !== "", right: around.right !== "" } : null
        menuMenu.popup(MenuEntries.categoryMenu({ categoryName: appsModel ? appsModel.categoryName(key) : key, edit: edit }, _t),
                       "category:" + key)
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
        // A tab along the bar.
        case "moveLeft": categoryEditing.moveAlong(c.key, c.tabs, -1); break
        case "moveRight": categoryEditing.moveAlong(c.key, c.tabs, 1); break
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
