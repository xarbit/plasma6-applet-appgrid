/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The right-click menus of the launcher's apps and folders: one app, a
    multi-selection, a favourites folder, the empty favourites area and a
    KRunner result. Each show*() reads what the menu is opened for, once, has
    js/menuentries.js list the rows, and shows them in a native menu
    (ActionMenu, #209); the row chosen comes back to run(). What the menus
    leave to the panel goes up as signals.
*/

pragma ComponentBehavior: Bound

import QtQuick
import "../js/favoriteid.js" as FavoriteId
import "../js/menuentries.js" as MenuEntries

Item {
    id: contextMenu

    // Launch / Hide go up to the panel for their confirmation; the rest run
    // inline (they are easy to undo).
    signal bulkLaunchRequested(var sids)
    signal bulkHideRequested(var sids)
    signal toggleSelectionRequested(string sid)
    signal clearSelectionRequested()
    signal openFolderRequested(string folderId)
    signal renameFolderRequested(string folderId)
    // "Also In": the menu's group at @p path, opened (docs/menu-editing.md).
    signal openMenuGroupRequested(string path)
    // A folder's "Launch All": its apps, for the bulk launch path.
    signal folderLaunchRequested(var sids)
    // A runner action ran: the launcher closes.
    signal closeRequested()

    // Where the menu opens: the pointer's last point in anchorItem.
    property alias anchorItem: menu.anchorItem
    property alias anchorPoint: menu.anchorPoint
    // The rows of the menu open last, and what it was opened for.
    readonly property alias entries: menu.entries
    property var context: _contextOf("", {})

    // What the menu was opened for, in one shape for every kind - an app, a
    // selection, a runner result, a folder, the empty area: a field a kind
    // does not set holds its empty value, never undefined (five writers
    // built five shapes).
    function _contextOf(kind, fields) {
        return Object.assign({
            kind: kind,
            storageId: "", desktopFile: "", sids: [],         // app, selection
            hideSids: [],                                     // selection: the ones it hides
            isFavorite: false, isHidden: false, linkedActivities: [],
            sourceIndex: -1, favoriteId: "",                  // runner
            folderId: "", members: [], isGlobal: false,       // folder
            menuFrom: null, menuScope: null                   // app, selection: its menu group, where it looked
        }, fields)
    }

    // The menu's groups (MenuTreeModel), while arranged in AppGrid: an app
    // shown where its category is known (menuEdits) is added to another,
    // and moved or taken out from the one it is in (menuFrom, its path;
    // null: not one - in several there) (docs/menu-editing.md). Set by the
    // host for each menu it opens.
    property var menuTree: null
    property bool menuEdits: false
    property var menuFrom: null
    // Where it looked for menuFrom (a tab's, a section's; "" all of the
    // menu; null the group open): an app in several there is moved out of
    // all of them outright ("Move from All 2 Categories to").
    property var menuScope: null

    property var appletInterface: null
    property var appsModel: null
    // Single source of truth for favourites (controllers/FavoritesManager):
    // the mutations, and the models read below.
    property var favoritesManager: null
    readonly property var sharedFavoritesModel: favoritesManager ? favoritesManager.sharedFavoritesModel : null
    // Favourites folders (issue #18).
    readonly property var favoritesGroupedModel: favoritesManager ? favoritesManager.favoritesGroupedModel : null
    // Per-activity favourites/folders opt-in; off keeps everything global and
    // hides the activity rows.
    property bool enableActivities: false
    // "Group favorites into folders"; off hides every folder row.
    property bool foldersEnabled: false
    // Opened on the favourites tab: no "Hide" for its favourites - a hidden
    // one stayed a favourite nobody saw, and "Remove from Favorites" is the
    // way out there. The recents row on it keeps it, greyed out for a
    // favourite as everywhere (_hideable).
    property bool inFavorites: false

    // The services the rows call:
    //   launcherActions  pin to the task manager, add to the desktop, edit
    //                    (LauncherActions), with the canPin/canAdd probes
    //   launchService    an app's jump-list actions (LaunchService)
    //   systemActions    Discover (SystemActions)
    //   runner           a KRunner result's actions (RunnerService)
    required property var launcherActions
    required property var launchService
    required property var systemActions
    required property var runner
    // How the apps were used (AppUsage): Forget on the recents row (#242).
    property var appUsage: null

    // Folders available at all (feature enabled + model present + editable).
    readonly property bool _canFolder: foldersEnabled && !!favoritesGroupedModel && favoritesGroupedModel.editable
    // Folders are single level: one is made or added to only at the top
    // level, never inside one. "Remove from Folder" works inside too. (#18)
    readonly property bool _canCreateFolder: _canFolder && !favoritesGroupedModel.canGoBack

    // Favourite rows lock out while a drag-reorder is in flight, so they
    // don't clobber the KActivities state mid-move.
    readonly property bool _favsLocked: !!appletInterface && appletInterface.isDragInFlight

    // i18ndc too: a word alone in a menu needs its context.
    readonly property var _t: ({ i18ndc: i18ndc, i18ndcp: i18ndcp })

    // The menu rows' state (MenuEntries.menuAppRows) for the apps @p sids,
    // or null: not from a group of an editable menu.
    function _menuState(sids) {
        if (!menuEdits || !menuTree || !menuTree.editable)
            return null
        return { from: menuFrom, scope: menuScope, groups: menuTree.groups(),
                 places: sids.length === 1 ? menuTree.placesOf(sids[0]) : [],
                 rootName: appsModel ? appsModel.categoryName(appsModel.rootAppsKey()) : "" }
    }

    function _folders() {
        return _canCreateFolder ? favoritesGroupedModel.favoriteFolders.map(f => ({ id: f.id, name: f.name })) : []
    }

    function showForApp(storageId, desktopFile, selectedSids, canSelect = true, fromRecents = false) {
        if (!storageId)
            return
        const sids = selectedSids || []
        const isSelected = sids.indexOf(storageId) >= 0
        if (isSelected && sids.length >= 2) {
            _showForSelection(storageId, sids, fromRecents)
            return
        }
        const isFavorite = !!favoritesManager && favoritesManager.isFavorite(storageId)
        const favorites = sharedFavoritesModel
        const activities = enableActivities && favorites ? favorites.activities() : []
        const linked = isFavorite && activities.length > 1 ? favorites.linkedActivitiesFor(FavoriteId.toPrefixed(storageId)) : []
        const isHidden = appsModel ? appsModel.isHidden(storageId) : false
        // An app by its .desktop file outside the menu: its file's
        // properties, no menu entry to edit.
        const appFile = launchService.isAppFile(storageId)
        context = _contextOf("app", { storageId: storageId, desktopFile: desktopFile,
                                      isFavorite: isFavorite, isHidden: isHidden, linkedActivities: linked,
                                      menuFrom: menuFrom, menuScope: menuScope })
        menu.popup(MenuEntries.appMenu({
            jumpActions: launchService.appActions(storageId) || [],
            // No manager: the favourites are switched off (GridPanel).
            favorites: !!favoritesManager,
            isFavorite: isFavorite,
            favoritesLocked: _favsLocked,
            inFolder: _canFolder && favoritesGroupedModel.folderOfMember(storageId).length > 0,
            canSelect: canSelect,
            isSelected: isSelected,
            // Both need the app's .desktop file: a favourite with none (a
            // System Settings module) would do nothing.
            canPin: launcherActions.canPinToTaskManager() && !!desktopFile,
            canAddToDesktop: launcherActions.canAddToDesktop() && !!desktopFile && !launcherActions.isOnDesktop(desktopFile),
            canDiscover: systemActions.canManageInDiscover(storageId),
            canEdit: !FavoriteId.isDocument(storageId) && !appFile,
            canHide: !(inFavorites && !fromRecents) && _appsOf([storageId]).length > 0,
            // Unhide always: a favourite hidden before this rule.
            hideEnabled: isHidden || _hideable([storageId]).length > 0,
            isHidden: isHidden,
            canAddToFolder: _canCreateFolder,
            folders: _folders(),
            currentFolderId: _canFolder ? favoritesGroupedModel.folderOfMember(storageId) : "",
            activities: activities,
            linkedActivities: linked,
            isFile: launchService.isFile(storageId),
            appFile: appFile,
            openWith: launchService.openWithFor(storageId) || [],
            canForget: fromRecents && !!appUsage,
            menu: fromRecents ? null : _menuState([storageId])
        }, _t), storageId)
    }

    // The apps of @p sids: what Hide is for, not a file or a link favourite.
    function _appsOf(sids) {
        return sids.filter(sid => !FavoriteId.isDocument(sid))
    }
    // Those of them that can be hidden now: no favourite, which would stay
    // one nobody saw - removed from them first, it can (greyed out until).
    function _hideable(sids) {
        return _appsOf(sids).filter(sid => !favoritesManager || !favoritesManager.isFavorite(sid))
    }

    function _showForSelection(storageId, sids, fromRecents) {
        const favoriteCount = favoritesManager ? sids.filter(sid => favoritesManager.isFavorite(sid)).length : 0
        const apps = inFavorites && !fromRecents ? [] : _appsOf(sids)
        const hideable = _hideable(apps)
        context = _contextOf("selection", { storageId: storageId, sids: sids, hideSids: hideable, menuFrom: menuFrom })
        menu.popup(MenuEntries.selectionMenu({
            count: sids.length,
            favorites: !!favoritesManager,
            fileCount: _desktopFiles(context).length,
            appCount: apps.length,
            hideCount: hideable.length,
            favoriteCount: favoriteCount,
            favoritesLocked: _favsLocked,
            canPin: launcherActions.canPinToTaskManager(),
            canAddToDesktop: launcherActions.canAddToDesktop(),
            canAddToFolder: _canCreateFolder,
            folders: _folders(),
            menu: _menuState(sids)
        }, _t), storageId)
    }

    function showForRunner(runnerSourceIndex, actions, favoriteId) {
        const favId = favoriteId || ""
        const canFavorite = favId.length > 0 && !!favoritesManager && !!favoritesGroupedModel
        context = _contextOf("runner", { sourceIndex: runnerSourceIndex, favoriteId: favId })
        menu.popup(MenuEntries.runnerMenu({
            canFavorite: canFavorite,
            isFavorite: canFavorite && favoritesManager.isFavorite(FavoriteId.stripPrefix(favId)),
            actions: actions || []
        }, _t), "runner:" + runnerSourceIndex)
    }

    function showForFolder(folderId) {
        if (!_canFolder || !folderId)
            return
        const members = favoritesGroupedModel.folderMembers(folderId)
        context = _contextOf("folder", { folderId: folderId, members: members,
                                         isGlobal: favoritesGroupedModel.isFolderGlobal(folderId) })
        menu.popup(MenuEntries.favoritesFolderMenu({
            memberCount: members.length,
            enableActivities: enableActivities,
            isGlobal: context.isGlobal
        }, _t), "folder:" + folderId)
    }

    // Whether it had a menu to show.
    function showForEmptyArea() {
        if (!_canCreateFolder)
            return false
        context = _contextOf("emptyArea", {})
        // A key, so the reopen guard covers it.
        menu.popup(MenuEntries.emptyAreaMenu(_t), "emptyArea")
        return true
    }

    function close() {
        menu.close()
    }

    // The row @p id (with @p arg) of the menu last opened was chosen.
    function run(id, arg) {
        const c = context
        const sid = c.storageId
        const folders = favoritesGroupedModel
        switch (id) {
        // One app.
        case "jumpAction": launchService.launchAction(sid, arg); break
        // A file favourite (#243). Opened: the launcher goes, as on a launch
        // (Kicker's file menu closes too) - opening a file is no app launch
        // that would close it on its own.
        case "openWith":
            launchService.openWith(arg, sid)
            closeRequested()
            break
        case "properties": launchService.showProperties(sid); break
        // The history may have gone while the menu was open.
        case "forget": if (appUsage) appUsage.forget(sid); break
        case "forgetAll": if (appUsage) appUsage.forgetAll(); break
        case "favorite":
            _setFavorite(c.kind === "runner" ? c.favoriteId : FavoriteId.toPrefixed(sid), arg !== "remove")
            break
        case "removeFromFolder": favoritesManager.removeFromAnyFolder(sid); break
        case "selection": toggleSelectionRequested(sid); break
        case "pin": _desktopFiles(c).forEach(file => launcherActions.pinToTaskManager(file)); break
        case "addToDesktop": _desktopFiles(c).forEach(file => launcherActions.addToDesktop(file)); break
        case "edit": launcherActions.editMenuItem(sid); break
        case "discover": systemActions.openInDiscover(sid); break
        case "hide":
            if (c.kind === "selection")
                bulkHideRequested(c.hideSids)
            else if (appsModel && c.isHidden)
                appsModel.unhideApp(sid)
            else if (appsModel)
                appsModel.hideByStorageId(sid)
            break
        case "allActivities": _setActivities([]); break
        case "activity": {
            // Toggle against the links as they are now, not as they were when
            // the menu opened: another launcher (or an earlier pick) may have
            // changed them, and the whole set is written back.
            const prefixed = FavoriteId.toPrefixed(c.storageId)
            const live = sharedFavoritesModel
            const linked = live ? live.linkedActivitiesFor(prefixed) : c.linkedActivities
            const isFavorite = favoritesManager ? favoritesManager.isFavorite(c.storageId) : c.isFavorite
            _setActivities(MenuEntries.toggledActivities(linked, isFavorite, arg))
            break
        }
        case "addToFolder":
        case "newFolder": {
            // Not a favourite yet: the folder favourites it (FavoritesStore).
            const members = c.kind === "selection" ? c.sids : [sid]
            if (id === "addToFolder")
                members.forEach(member => folders.addToFolder(arg, member))
            else
                // Named like every new folder: a cancelled rename left a
                // folder with no name.
                folders.createFolderFromMembers(members, i18nd("dev.xarbit.appgrid", "New Group"))
            if (c.kind === "selection")
                clearSelectionRequested()
            break
        }
        // A multi-selection.
        case "addFavorites": favoritesManager.addFavorites(c.sids); break
        case "removeFavorites": c.sids.forEach(s => favoritesManager.removeFavorite(s)); break
        case "launch": bulkLaunchRequested(c.sids); break
        case "copyPaths": _copyText(_desktopFiles(c).join("\n")); break
        // A favourites folder; the empty area.
        case "openFolder": openFolderRequested(c.folderId); break
        // The menu's groups (docs/menu-editing.md): the app, or the selection.
        case "menuMove": menuTree.moveApps(_menuApps(c), c.menuFrom, arg); break
        case "menuMoveAll": menuTree.moveAppsUnder(_menuApps(c), c.menuScope, arg); break
        case "menuCopy": menuTree.copyApps(_menuApps(c), arg); break
        case "menuRemove": menuTree.removeApps(_menuApps(c), c.menuFrom); break
        case "openMenuGroup": openMenuGroupRequested(arg); break
        case "launchAll": folderLaunchRequested(c.members); break
        case "renameFolder": renameFolderRequested(c.folderId); break
        case "folderGlobal": folders.setFolderGlobal(c.folderId, !c.isGlobal); break
        case "ungroupFolder": folders.ungroupFolder(c.folderId); break
        case "createFolder": folders.createEmptyFolder(i18nd("dev.xarbit.appgrid", "New Group")); break
        // A KRunner result.
        case "runnerAction":
            if (runner.runAction(c.sourceIndex, arg))
                closeRequested()
            break
        }
    }

    // The apps a menu edit acts on: the selection's, or the one app's.
    function _menuApps(c) {
        return c.kind === "selection" ? c.sids : [c.storageId]
    }

    // Do what the row said for an already-prefixed favourite id: the state
    // may have moved since the menu opened (another launcher, Kickoff).
    function _setFavorite(id, add) {
        if (!favoritesManager || !id)
            return
        const sid = FavoriteId.stripPrefix(id)
        if (add)
            favoritesManager.addFavorite(sid)
        else if (favoritesManager.isFavorite(sid))
            favoritesManager.removeFavorite(sid)
    }

    // Through the favourites model, the one way QML changes them (#243).
    function _setActivities(activityIds) {
        if (favoritesGroupedModel)
            favoritesGroupedModel.pinToActivities(FavoriteId.toPrefixed(context.storageId), activityIds)
    }

    // The .desktop files the open menu acts on: the app's, or the selected
    // apps' that have one.
    function _desktopFiles(c) {
        if (c.kind !== "selection")
            return c.desktopFile ? [c.desktopFile] : []
        const files = []
        for (const sid of c.sids) {
            const app = appsModel ? appsModel.getByStorageId(sid) : null
            if (app && app.desktopFile)
                files.push(app.desktopFile)
        }
        return files
    }

    function _copyText(text) {
        systemActions.copyText(text)
    }

    readonly property bool reopenGuarded: menu.reopenGuarded
    readonly property bool opened: menu.opened

    ActionMenu {
        id: menu
        onTriggered: (id, arg) => contextMenu.run(id, arg)
    }
}
