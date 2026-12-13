/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Right-click context menu. Splits into two PlasmaComponents.Menu
    instances so each only holds items relevant to its mode — gating
    items inside one shared Menu via `visible: false` left ghost layout
    rows because PlasmaComponents.MenuItem's internal padding/insets
    don't fully collapse with implicitHeight=0. Truly-conditional items
    (jumplist, bulk Add/Remove favorites) use Instantiator so
    non-applicable rows don't exist at all.
*/

pragma ComponentBehavior: Bound

import QtQuick
import org.kde.plasma.components as PlasmaComponents
import "../js/favoriteid.js" as FavoriteId
import "../js/richtext.js" as RichText

Item {
    id: contextMenu

    // Launch/Hide go up to GridPanel for Kirigami.PromptDialog gating.
    // Pin / Desktop / Copy run inline (immediately reversible).
    signal bulkLaunchRequested(var sids)
    signal bulkHideRequested(var sids)
    signal toggleSelectionRequested(string sid)

    property var appletInterface: null
    property var appsModel: null
    property var sharedFavoritesModel: null

    // Plasmoid-glue callbacks, injected from the boundary:
    //   appActions(sid) -> list        launchAppAction(sid, actionName)
    //   canManageInDiscover(sid) -> bool   openInDiscover(sid)
    //   pinToTaskManager(df)           addToDesktop(df)
    //   editApplication(sid)           runRunnerAction(rowIdx, actionIdx)
    // Hidden-apps list persists via AppFilterModel.hiddenAppsChanged
    // (GridPanel listens), so menu items just mutate the model.
    required property var appActions
    required property var launchAppAction
    required property var canManageInDiscover
    required property var openInDiscover
    required property var pinToTaskManager
    required property var addToDesktop
    required property var editApplication
    required property var runRunnerAction

    // Popup snapshot — populated by showForApp() before popping the
    // appropriate Menu. Lives here so both child Menus + their dynamic
    // delegates share one source of truth.
    property string popupStorageId: ""
    property string popupDesktopFile: ""
    property bool popupIsFavorite: false
    property bool popupIsHidden: false
    property var popupActions: []
    property list<string> popupSelectedSids: []
    property bool popupIsSelected: false
    // Whether the originating view supports multi-select. Search-results
    // + recents don't; gates the "Add/Remove from Selection" item out of
    // the single menu so it stops looking like a silent no-op.
    property bool popupCanSelect: true
    readonly property bool isMultiSelect: popupIsSelected
                                          && popupSelectedSids.length >= 2
    property int popupNonFavCount: 0
    property int popupFavCount: 0
    // KRunner row context: the RunnerFilterModel proxy row (the
    // sourceIndex on a runner row from UnifiedSearchModel.get) whose
    // secondary actions the runnerMenu is showing, plus the list itself.
    property int popupRunnerSourceIndex: -1
    property var popupRunnerActions: []

    // Favorites-mutation rows lock out while a drag-reorder is in flight
    // to avoid clobbering KAStats state mid-move.
    readonly property bool _favsLocked: appletInterface
                                        && appletInterface.isDragInFlight

    // Same-row reclick guard. Menu's onAboutToHide fires synchronously on
    // click-outside dismissal, then the same click continues to the source
    // and re-emits contextMenuRequested. Storing the just-closed storageId
    // turns that into a clean toggle inside the 250 ms window.
    property string _lastClosedStorageId: ""
    Timer {
        id: reopenGuard
        interval: 250
        onTriggered: contextMenu._lastClosedStorageId = ""
    }
    function _trackClose() {
        _lastClosedStorageId = popupStorageId
        reopenGuard.restart()
    }

    // Kill the rubber-band overshoot when a menu overflows the popup and
    // scrolls (long jumplists like Steam) — #154. Called on aboutToShow
    // rather than Component.onCompleted because PlasmaComponents.Menu
    // constructs contentItem lazily on first open; running earlier would
    // silently no-op. The assignment is idempotent across re-opens.
    function _stopMenuBounce(menu) {
        if (menu.contentItem && "boundsBehavior" in menu.contentItem)
            menu.contentItem.boundsBehavior = Flickable.StopAtBounds
    }

    function showForApp(storageId, desktopFile, selectedSids, canSelect = true) {
        if (storageId && _lastClosedStorageId === storageId) {
            _lastClosedStorageId = ""
            reopenGuard.stop()
            return
        }
        popupStorageId = storageId
        popupDesktopFile = desktopFile
        popupSelectedSids = selectedSids || []
        popupIsSelected = popupSelectedSids.indexOf(storageId) >= 0
        popupCanSelect = canSelect
        popupIsHidden = appsModel ? appsModel.isHidden(storageId) : false
        const prefixed = FavoriteId.toPrefixed(storageId)
        popupIsFavorite = sharedFavoritesModel
                          ? sharedFavoritesModel.isFavorite(prefixed)
                          : false

        var favs = 0
        if (isMultiSelect && sharedFavoritesModel) {
            for (var i = 0; i < popupSelectedSids.length; ++i) {
                if (sharedFavoritesModel.isFavorite(
                        FavoriteId.toPrefixed(popupSelectedSids[i])))
                    ++favs
            }
        }
        popupFavCount = favs
        popupNonFavCount = popupSelectedSids.length - favs
        popupActions = isMultiSelect ? [] : (contextMenu.appActions(storageId) || [])

        if (isMultiSelect)
            bulkMenu.popup()
        else
            singleMenu.popup()
    }

    function showForRunner(runnerSourceIndex, actions) {
        if (!actions || actions.length === 0)
            return
        popupRunnerSourceIndex = runnerSourceIndex
        popupRunnerActions = actions
        runnerMenu.popup()
    }

    // Position of @p item in @p menu, or -1. Conditional entries are
    // inserted next to a fixed entry: an Instantiator's own index says
    // nothing about where it sits in the menu (0 for one without a model).
    function _indexIn(menu, item) {
        for (let i = 0; i < menu.count; ++i) {
            if (menu.itemAt(i) === item)
                return i
        }
        return -1
    }

    function close() {
        singleMenu.close()
        bulkMenu.close()
        runnerMenu.close()
    }

    function _desktopFileFor(sid) {
        if (!appsModel || !sid) return ""
        const a = appsModel.getByStorageId(sid)
        return (a && a.desktopFile) ? a.desktopFile : ""
    }

    function _bulkAdd(addFn) {
        if (!appsModel) return
        const sids = popupSelectedSids
        for (var i = 0; i < sids.length; ++i) {
            const df = _desktopFileFor(sids[i])
            if (df) addFn(df)
        }
    }

    function _bulkSetFavorite(addNotRemove) {
        if (!sharedFavoritesModel) return
        const sids = popupSelectedSids
        for (var i = 0; i < sids.length; ++i) {
            const prefixed = FavoriteId.toPrefixed(sids[i])
            const isFav = sharedFavoritesModel.isFavorite(prefixed)
            if (addNotRemove && !isFav)
                sharedFavoritesModel.addFavorite(prefixed)
            else if (!addNotRemove && isFav)
                sharedFavoritesModel.removeFavorite(prefixed)
        }
    }

    function _copySelectedPaths() {
        const sids = popupSelectedSids
        var paths = []
        for (var i = 0; i < sids.length; ++i) {
            const df = _desktopFileFor(sids[i])
            if (df) paths.push(df)
        }
        bulkPathClipboard.text = paths.join("\n")
        bulkPathClipboard.selectAll()
        bulkPathClipboard.copy()
    }

    // Hidden TextEdit clipboard sink — same pattern as PrefixInfoView,
    // sidesteps QtQuick.Dialogs / Clipboard plugin imports.
    TextEdit { id: bulkPathClipboard; visible: false }

    PlasmaComponents.Menu {
        id: singleMenu

        onAboutToHide: contextMenu._trackClose()
        onAboutToShow: contextMenu._stopMenuBounce(singleMenu)

        Instantiator {
            model: contextMenu.popupActions
            delegate: PlasmaComponents.MenuItem {
                required property var modelData
                icon.name: modelData.icon || ""
                text: RichText.neutralize(modelData.text) // a .desktop action's Name
                onClicked: {
                    contextMenu.launchAppAction(contextMenu.popupStorageId, modelData.name)
                    singleMenu.close()
                }
            }
            onObjectAdded: (idx, obj) => singleMenu.insertItem(idx, obj)
            onObjectRemoved: (idx, obj) => singleMenu.removeItem(obj)
        }

        PlasmaComponents.MenuItem {
            id: favoriteItem
            icon.name: contextMenu.popupIsFavorite ? "bookmark-remove" : "bookmark-new"
            text: contextMenu.popupIsFavorite
                  ? i18nd("dev.xarbit.appgrid", "Remove from Favorites")
                  : i18nd("dev.xarbit.appgrid", "Add to Favorites")
            enabled: !contextMenu._favsLocked
            onClicked: {
                if (!contextMenu.sharedFavoritesModel) return
                const sid = contextMenu.popupStorageId
                if (!sid) return
                const prefixed = FavoriteId.toPrefixed(sid)
                // Do what the row said when shown, not a toggle of what is
                // true now: favourited meanwhile in another launcher, "Add"
                // removed it (port of main c1f39df).
                const now = contextMenu.sharedFavoritesModel.isFavorite(prefixed)
                if (contextMenu.popupIsFavorite && now)
                    contextMenu.sharedFavoritesModel.removeFavorite(prefixed)
                else if (!contextMenu.popupIsFavorite && !now)
                    contextMenu.sharedFavoritesModel.addFavorite(prefixed)
            }
        }

        // Instantiator + active rather than `visible: false` so the row
        // doesn't leave a blank padding gap when the originating view
        // (search-results, prefix view) has no multi-select.
        Instantiator {
            active: contextMenu.popupCanSelect
            delegate: PlasmaComponents.MenuItem {
                icon.name: contextMenu.popupIsSelected ? "edit-select-none" : "edit-select-all"
                text: contextMenu.popupIsSelected
                      ? i18nd("dev.xarbit.appgrid", "Remove from Selection")
                      : i18nd("dev.xarbit.appgrid", "Add to Selection")
                onClicked: contextMenu.toggleSelectionRequested(contextMenu.popupStorageId)
            }
            // Right after Add to Favorites.
            onObjectAdded: (idx, obj) => singleMenu.insertItem(
                contextMenu._indexIn(singleMenu, favoriteItem) + 1, obj)
            onObjectRemoved: (idx, obj) => singleMenu.removeItem(obj)
        }

        Instantiator {
            active: contextMenu.popupCanSelect
            delegate: PlasmaComponents.MenuSeparator {}
            // Right before Pin to Task Manager, so it closes the group
            // whichever of the two Instantiators adds its item first.
            onObjectAdded: (idx, obj) => singleMenu.insertItem(
                contextMenu._indexIn(singleMenu, pinItem), obj)
            onObjectRemoved: (idx, obj) => singleMenu.removeItem(obj)
        }

        // Both need the app's .desktop file: a favourite with none (a System
        // Settings module) would do nothing (port of main 142b74a).
        PlasmaComponents.MenuItem {
            id: pinItem
            visible: contextMenu.popupDesktopFile.length > 0
            height: visible ? implicitHeight : 0
            icon.name: "pin"
            text: i18nd("dev.xarbit.appgrid", "Pin to Task Manager")
            onClicked: contextMenu.pinToTaskManager(contextMenu.popupDesktopFile)
        }

        PlasmaComponents.MenuItem {
            visible: contextMenu.popupDesktopFile.length > 0
            height: visible ? implicitHeight : 0
            icon.name: "desktop"
            text: i18nd("dev.xarbit.appgrid", "Add to Desktop")
            onClicked: contextMenu.addToDesktop(contextMenu.popupDesktopFile)
        }

        PlasmaComponents.MenuItem {
            icon.name: "document-edit"
            text: i18nd("dev.xarbit.appgrid", "Edit Application")
            onClicked: contextMenu.editApplication(contextMenu.popupStorageId)
        }

        // Truly-conditional item — Instantiator creates/destroys instead
        // of visible:false, which leaves a blank row in PlasmaComponents.Menu.
        Instantiator {
            active: contextMenu.canManageInDiscover(contextMenu.popupStorageId)
            delegate: PlasmaComponents.MenuItem {
                icon.name: "plasmadiscover"
                text: i18nd("dev.xarbit.appgrid", "Manage in Discover…")
                onClicked: contextMenu.openInDiscover(contextMenu.popupStorageId)
            }
            // Last of the app's group, above the separator before Hide.
            onObjectAdded: (idx, obj) => singleMenu.insertItem(
                contextMenu._indexIn(singleMenu, hideSeparator), obj)
            onObjectRemoved: (idx, obj) => singleMenu.removeItem(obj)
        }

        PlasmaComponents.MenuSeparator { id: hideSeparator }

        PlasmaComponents.MenuItem {
            icon.name: contextMenu.popupIsHidden ? "view-visible" : "view-hidden"
            text: contextMenu.popupIsHidden
                  ? i18nd("dev.xarbit.appgrid", "Unhide Application")
                  : i18nd("dev.xarbit.appgrid", "Hide Application")
            onClicked: {
                if (!contextMenu.appsModel || !contextMenu.popupStorageId) return
                if (contextMenu.popupIsHidden)
                    contextMenu.appsModel.unhideApp(contextMenu.popupStorageId)
                else
                    contextMenu.appsModel.hideByStorageId(contextMenu.popupStorageId)
            }
        }
    }

    PlasmaComponents.Menu {
        id: bulkMenu

        onAboutToHide: contextMenu._trackClose()
        onAboutToShow: contextMenu._stopMenuBounce(bulkMenu)

        // Add N inserts at 0 (top). Remove N lands at 0 or 1 based on
        // whether Add N is already present — both at top, Add N above.
        Instantiator {
            active: contextMenu.popupNonFavCount > 0
            delegate: PlasmaComponents.MenuItem {
                icon.name: "bookmark-new"
                text: i18ndp("dev.xarbit.appgrid",
                             "Add %1 to Favorites", "Add %1 to Favorites",
                             contextMenu.popupNonFavCount)
                enabled: !contextMenu._favsLocked
                onClicked: contextMenu._bulkSetFavorite(true)
            }
            onObjectAdded: (idx, obj) => bulkMenu.insertItem(0, obj)
            onObjectRemoved: (idx, obj) => bulkMenu.removeItem(obj)
        }

        Instantiator {
            active: contextMenu.popupFavCount > 0
            delegate: PlasmaComponents.MenuItem {
                icon.name: "bookmark-remove"
                text: i18ndp("dev.xarbit.appgrid",
                             "Remove %1 from Favorites", "Remove %1 from Favorites",
                             contextMenu.popupFavCount)
                enabled: !contextMenu._favsLocked
                onClicked: contextMenu._bulkSetFavorite(false)
            }
            onObjectAdded: (idx, obj) => bulkMenu.insertItem(
                contextMenu.popupNonFavCount > 0 ? 1 : 0, obj)
            onObjectRemoved: (idx, obj) => bulkMenu.removeItem(obj)
        }

        PlasmaComponents.MenuItem {
            icon.name: "pin"
            text: i18ndp("dev.xarbit.appgrid",
                         "Pin %1 to Task Manager", "Pin %1 to Task Manager",
                         contextMenu.popupSelectedSids.length)
            onClicked: contextMenu._bulkAdd(contextMenu.pinToTaskManager)
        }

        PlasmaComponents.MenuItem {
            icon.name: "desktop"
            text: i18ndp("dev.xarbit.appgrid",
                         "Add %1 to Desktop", "Add %1 to Desktop",
                         contextMenu.popupSelectedSids.length)
            onClicked: contextMenu._bulkAdd(contextMenu.addToDesktop)
        }

        PlasmaComponents.MenuItem {
            icon.name: "system-run"
            text: i18ndp("dev.xarbit.appgrid",
                         "Launch %1 application", "Launch %1 applications",
                         contextMenu.popupSelectedSids.length)
            onClicked: contextMenu.bulkLaunchRequested(contextMenu.popupSelectedSids)
        }

        PlasmaComponents.MenuSeparator {}

        PlasmaComponents.MenuItem {
            icon.name: "edit-copy"
            text: i18ndp("dev.xarbit.appgrid",
                         "Copy %1 path", "Copy %1 paths",
                         contextMenu.popupSelectedSids.length)
            onClicked: contextMenu._copySelectedPaths()
        }

        PlasmaComponents.MenuItem {
            icon.name: "view-hidden"
            text: i18ndp("dev.xarbit.appgrid",
                         "Hide %1 application", "Hide %1 applications",
                         contextMenu.popupSelectedSids.length)
            onClicked: contextMenu.bulkHideRequested(contextMenu.popupSelectedSids)
        }

        PlasmaComponents.MenuSeparator {}

        PlasmaComponents.MenuItem {
            icon.name: "edit-select-none"
            text: i18nd("dev.xarbit.appgrid", "Remove from Selection")
            onClicked: contextMenu.toggleSelectionRequested(contextMenu.popupStorageId)
        }
    }

    // KRunner secondary actions (e.g. calculator "Copy result"). Same menu
    // owner as the app context menus so bounds/padding/close-tracking fixes
    // apply once.
    PlasmaComponents.Menu {
        id: runnerMenu

        // PlasmaComponents.Menu defaults to max(background.implicitHeight,
        // content) + padding so a KSvg-frame minimum bleeds through as
        // dead space for short menus; force content-driven sizing here,
        // the app menus stay tall enough on their own that they don't
        // need this.
        implicitHeight: contentItem.implicitHeight + topPadding + bottomPadding

        onAboutToHide: contextMenu._trackClose()
        onAboutToShow: contextMenu._stopMenuBounce(runnerMenu)

        Instantiator {
            model: contextMenu.popupRunnerActions
            delegate: PlasmaComponents.MenuItem {
                required property var modelData
                required property int index
                icon.name: modelData.icon || ""
                text: RichText.neutralize(modelData.text) // a runner's action label
                onClicked: {
                    // KRunner's index, not this row's: empty actions are left out.
                    contextMenu.runRunnerAction(contextMenu.popupRunnerSourceIndex, modelData.index)
                    runnerMenu.close()
                }
            }
            onObjectAdded: (idx, obj) => runnerMenu.insertItem(idx, obj)
            onObjectRemoved: (idx, obj) => runnerMenu.removeItem(obj)
        }
    }
}
