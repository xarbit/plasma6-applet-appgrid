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
import "../js/richtext.js" as RichText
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
    // The next menu at @p item's (@p x, @p y): one opened from the keyboard,
    // at the current cell (GridHost.menuAnchorRequested).
    function anchorAt(item, x, y) {
        if (item)
            _pointer = item.mapToItem(menus, x, y)
    }

    // @p scope: the menu path the app was shown under - a section's or
    // sub-section's (the category sections); undefined: the flat grid's.
    // Where its menu edits start: CategoryEditing.originOf.
    function showForApp(storageId, desktopFile, selectedSids, canSelect = true, fromRecents = false, scope = undefined) {
        const sids = (selectedSids || []).length >= 2 && selectedSids.indexOf(storageId) >= 0 ? selectedSids : [storageId]
        const origin = fromRecents || !categoryEditing ? { edits: false, from: null, scope: null } : categoryEditing.originOf(sids, scope)
        appMenu.menuEdits = origin.edits
        appMenu.menuFrom = origin.from
        appMenu.menuScope = origin.scope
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
    // No favourites' group to make there: a category, arranged in AppGrid,
    // on the top level - the flat grid's (review 2026-12-20, U1).
    function showForEmptyArea() {
        if (!appMenu.showForEmptyArea())
            showForMenuEmptyArea("")
    }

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
            ? { path: path, groups: _menuModel.groups(), own: _menuModel.isOwnGroup(path), changed: _menuModel.isChangedGroup(path),
                deletable: _menuModel.canDeleteGroup(path) } : null
        menuMenu.popup(MenuEntries.menuFolderMenu({ appCount: _menuContext.appIds.length, canOpen: canOpen, edit: edit }, _t),
                       "menuFolder:" + menuPath)
    }

    // The empty space of the group shown, arranged in AppGrid: a new group.
    function showForMenuEmptyArea(path) {
        if (!_menuModel || !_menuModel.editable || !launcherDialogs)
            return
        _menuContext = { kind: "menuEmptyArea", path: path !== undefined ? path : _menuModel.currentPath }
        menuMenu.popup(MenuEntries.menuEmptyAreaMenu(_t), "menuEmptyArea")
    }

    // A tab of the category bar, by key, @p tabs the bar's categories in
    // order: its edits while the menu is arranged here (categoryEditing),
    // and kmenuedit. @p at: the tab, to open below it (from the keyboard),
    // else where the pointer is.
    function showForCategory(key, tabs, at) {
        if (at)
            _pointer = at.mapToItem(menus, 0, at.height)
        const editing = categoryEditing
        const path = editing ? editing.groupOf(key) : ""
        const near = editing ? editing.neighbours(key, tabs) : { left: "", right: "" }
        // Left / right as the bar shows them: a mirrored one has the
        // earlier tab on the right (review 2026-12-20, U8).
        const around = mirrored ? { left: near.right, right: near.left } : near
        _menuContext = { kind: "category", key: key, path: path, tabs: tabs || [] }
        const edit = path !== "" && editing.editable && launcherDialogs
            ? { path: path, groups: _menuModel.groups(), own: _menuModel.isOwnGroup(path), changed: _menuModel.isChangedGroup(path),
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
    // A right-to-left bar: its tabs run the other way.
    property bool mirrored: Application.layoutDirection === Qt.RightToLeft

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
            // Named in the title; a system one's translations go with a
            // new name, which it says (review 2026-12-20, U11).
            launcherDialogs.editGroup(i18ndc("dev.xarbit.appgrid", "@title:window %1 a category", "Edit Category “%1”", _groupName(c.path)),
                                      group ? group.name : c.path,
                                      group ? group.icon : "", _themeIcons,
                                      (name, icon) => _menuModel.editGroup(c.path, name, icon),
                                      _menuModel.isOwnGroup(c.path) ? "" : i18nd("dev.xarbit.appgrid", "A new name replaces the category's translated names in every language."))
            break
        }
        case "sortGroup":
            // Asks only when an order set by hand would go (U3).
            if (!_menuModel.hasOwnOrder(c.path)) {
                _menuModel.sortGroup(c.path)
                break
            }
            launcherDialogs.confirm(i18ndc("dev.xarbit.appgrid", "@title:window %1 a category", "Sort “%1” A–Z?", _groupName(c.path)),
                            i18nd("dev.xarbit.appgrid", "The order you set by hand goes: its apps and categories are listed alphabetically, in every launcher."),
                            () => _menuModel.sortGroup(c.path),
                            i18ndc("dev.xarbit.appgrid", "@action:button", "Sort A–Z"), "view-sort-ascending")
            break
        // A tab along the bar.
        case "moveLeft": categoryEditing.moveAlong(c.key, c.tabs, mirrored ? 1 : -1); break
        case "moveRight": categoryEditing.moveAlong(c.key, c.tabs, mirrored ? -1 : 1); break
        case "restoreGroup":
            launcherDialogs.confirm(i18ndc("dev.xarbit.appgrid", "@title:window %1 a category", "Restore “%1” to Its Default?", _groupName(c.path)),
                            i18nd("dev.xarbit.appgrid", "Its name, icon, apps and order become the system's again, in every launcher: apps moved in or out go back, and categories made inside it are removed."),
                            () => _menuModel.restoreGroup(c.path),
                            i18ndc("dev.xarbit.appgrid", "@action:button", "Restore Default"), "edit-undo")
            break
        case "deleteGroup": {
            const count = _menuModel.appCount(c.path)
            launcherDialogs.confirm(i18ndc("dev.xarbit.appgrid", "@title:window %1 a category", "Delete “%1”?", _groupName(c.path)),
                            i18ndp("dev.xarbit.appgrid",
                                   "Its %1 app and the categories inside it leave the application menu, unless the app is in another category too. It stays installed. To bring the category back, use Restore an Earlier Menu under General → System.",
                                   "Its %1 apps and the categories inside it leave the application menu, unless an app is in another category too. They stay installed. To bring the category back, use Restore an Earlier Menu under General → System.",
                                   count),
                            () => _menuModel.deleteGroup(c.path),
                            i18ndc("dev.xarbit.appgrid", "@action:button", "Delete Category"), "edit-delete")
            break
        }
        case "newGroup": _newGroupIn(c.path); break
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
    // For a dialog's heading, which reads markup (AutoText): a name from a
    // .directory file shows as typed, never as a tag (review 2026-12-27,
    // F21-DS).
    function _groupName(path) {
        const group = _group(path)
        return RichText.neutralize(group ? group.name : path)
    }

    // The menu's own: a group moved by its "Move to" (the arg is where).
    function _newGroupIn(parent) {
        launcherDialogs.editGroup(i18ndc("dev.xarbit.appgrid", "@title:window", "New Category"), "", "", _themeIcons,
                                  (name, icon) => _menuModel.createGroup(parent, name, [], icon))
    }

    function _runMenuWith(id, arg) {
        if (id === "moveGroup" && _menuModel)
            _menuModel.moveGroup(_menuContext.path, arg)
        else if (id === "newGroup" && arg !== null && arg !== undefined)
            _newGroupIn(arg)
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
