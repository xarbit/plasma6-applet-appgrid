/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Coverage for js/menuentries.js: the rows of every context menu (#209),
    their order, their state and what a row's id and arg say.
*/

import QtQuick
import QtTest

import "../../package/contents/ui/js/menuentries.js" as MenuEntries

TestCase {
    id: testCase
    name: "MenuEntries"

    readonly property var t: ({
        i18ndc: (domain, context, text, ...args) => args.reduce((s, a, i) => s.replace("%" + (i + 1), a), text),
        i18ndcp: (domain, context, one, many, n) => (n === 1 ? one : many).replace("%1", n)
    })

    // "id" per action, "---" per separator, "[text: …]" per submenu.
    function shape(rows) {
        return rows.map(r => r.type === "separator" ? "---"
                        : r.subActions ? "[" + r.text + ": " + shape(r.subActions) + "]"
                        : r.id).join(" ")
    }

    function app(extra) {
        return Object.assign({
            jumpActions: [], isFavorite: false, favoritesLocked: false, inFolder: false,
            canSelect: false, isSelected: false, canPin: false, canAddToDesktop: false, canEdit: true,
            canDiscover: false, isHidden: false, canAddToFolder: false, folders: [],
            currentFolderId: "", activities: [], linkedActivities: []
        }, extra || {})
    }

    // A tab or newline in a .desktop action's name is no shortcut column.
    function test_controlCharactersAreFolded() {
        const rows = MenuEntries.appMenu(app({ jumpActions: [{ name: "x", text: "Open\tCtrl+Alt+Del\nNow", icon: "" }] }), t)
        compare(rows[0].text, "Open Ctrl+Alt+Del Now")
    }

    // A document favourite has no menu entry to edit (review 2026-12-14
    // second round, F26-GLM: "Edit Application" handed kmenuedit a path).
    function test_aDocumentHasNoEditEntry() {
        compare(shape(MenuEntries.appMenu(app({ canEdit: false }), t)), "favorite --- hide")
    }

    function test_appMenuShortest() {
        compare(shape(MenuEntries.appMenu(app(), t)), "favorite edit --- hide")
    }

    function test_appMenuEverything() {
        const rows = MenuEntries.appMenu(app({
            jumpActions: [{ name: "new", text: "New Window", icon: "" }],
            inFolder: true, canSelect: true, canPin: true, canAddToDesktop: true, canDiscover: true,
            canAddToFolder: true, folders: [{ id: "f1", name: "Games" }],
            activities: [{ id: "a1", name: "Work" }, { id: "a2", name: "Home" }]
        }), t)
        compare(shape(rows), "jumpAction favorite removeFromFolder selection --- pin addToDesktop edit discover"
                + " [Add to Folder: addToFolder --- newFolder]"
                + " [Show in Favorites: allActivities --- activity activity] --- hide")
        compare(rows[0].arg, "new", "a jump action says which")
        compare(rows[0].text, "New Window")
    }

    // One activity: nothing to choose between.
    function test_noActivityMenuForOne() {
        verify(shape(MenuEntries.appMenu(app({ activities: [{ id: "a1", name: "Work" }] }), t)).indexOf("Show in") < 0)
    }

    function test_appMenuStates() {
        const rows = MenuEntries.appMenu(app({ isFavorite: true, favoritesLocked: true, isHidden: true,
                                                canSelect: true, isSelected: true }), t)
        compare(rows[0].text, "Remove from Favorites")
        verify(!rows[0].enabled, "locked while a drag is in flight")
        compare(rows[1].text, "Remove from Selection")
        compare(rows[rows.length - 1].text, "Unhide Application")
    }

    // The folder the app is in is disabled; names show as typed.
    function test_folderTarget() {
        const sub = MenuEntries.appMenu(app({
            canAddToFolder: true, currentFolderId: "f1",
            folders: [{ id: "f1", name: "Tom & Jerry" }, { id: "f2", name: "" }]
        }), t).find(r => r.subActions).subActions
        compare(sub[0].text, "Tom && Jerry", "& is not a shortcut")
        verify(!sub[0].enabled, "the app's own folder")
        compare(sub[1].text, "Folder", "an unnamed one")
        verify(sub[1].enabled)
        compare(sub[1].arg, "f2")
        compare(shape(MenuEntries.appMenu(app({ canAddToFolder: true }), t).find(r => r.subActions).subActions),
                "newFolder", "no folders yet: no separator")
    }

    function test_activityChecks() {
        const acts = [{ id: "a1", name: "Work" }, { id: "a2", name: "Home" }]
        const checked = s => MenuEntries.activityTarget(s, t).subActions
            .filter(r => r.checkable).map(r => r.checked ? 1 : 0).join("")
        compare(checked({ activities: acts, linkedActivities: [], isFavorite: true }), "100", "all activities")
        compare(checked({ activities: acts, linkedActivities: ["a2"], isFavorite: true }), "001")
        compare(checked({ activities: acts, linkedActivities: [], isFavorite: false }), "000", "not a favourite")
    }

    function test_toggledActivities() {
        compare(MenuEntries.toggledActivities([], true, "a1").join(), "a1", "from all, narrows")
        compare(MenuEntries.toggledActivities([], false, "a1").join(), "a1", "a non-favourite")
        compare(MenuEntries.toggledActivities(["a1"], true, "a2").join(), "a1,a2")
        compare(MenuEntries.toggledActivities(["a1", "a2"], true, "a1").join(), "a2")
        compare(MenuEntries.toggledActivities(["a1"], true, "a1").length, 0, "the last one: all again")
    }

    function test_selectionMenu() {
        const base = { count: 3, favoriteCount: 1, favoritesLocked: false, canPin: true, canAddToDesktop: false,
                       canAddToFolder: true, folders: [] }
        const rows = MenuEntries.selectionMenu(base, t)
        compare(shape(rows), "addFavorites removeFavorites pin launch [Add to Folder: newFolder]"
                + " --- copyPaths hide --- selection")
        compare(rows[0].text, "Add 2 to Favorites")
        compare(rows[1].text, "Remove 1 from Favorites")
        compare(rows[3].text, "Launch 3 applications")
        compare(shape(MenuEntries.selectionMenu(Object.assign({}, base, { favoriteCount: 3, canPin: false, canAddToFolder: false }), t)),
                "removeFavorites launch --- copyPaths hide --- selection")
        // The file rows count the apps with a .desktop file, and leave when
        // there is none (review 2026-12-14, F23-DS).
        const files = MenuEntries.selectionMenu(Object.assign({}, base, { fileCount: 2, canAddToDesktop: true }), t)
        compare(files.find(r => r.id === "pin").text, "Pin 2 to Task Manager")
        compare(files.find(r => r.id === "addToDesktop").text, "Add 2 to Desktop")
        compare(files.find(r => r.id === "copyPaths").text, "Copy 2 paths")
        compare(shape(MenuEntries.selectionMenu(Object.assign({}, base, { fileCount: 0, canAddToFolder: false }), t)),
                "addFavorites removeFavorites launch --- hide --- selection")
    }

    function test_folderMenus() {
        compare(shape(MenuEntries.favoritesFolderMenu({ memberCount: 2, enableActivities: false, isGlobal: false }, t)),
                "openFolder launchAll renameFolder --- ungroupFolder")
        const rows = MenuEntries.favoritesFolderMenu({ memberCount: 0, enableActivities: true, isGlobal: true }, t)
        compare(shape(rows), "openFolder launchAll renameFolder folderGlobal --- ungroupFolder")
        verify(!rows[1].enabled, "an empty folder launches nothing")
        verify(rows[3].checked)
        compare(shape(MenuEntries.menuFolderMenu({ appCount: 1 }, t)), "openFolder launchAll editMenu")
        verify(!MenuEntries.menuFolderMenu({ appCount: 0 }, t)[1].enabled)
        // It says how many it launches: the folder's own apps, not the
        // subtree its tile counts (A7-DS).
        compare(MenuEntries.menuFolderMenu({ appCount: 3 }, t)[1].text, "Launch 3 Apps")
        // A sub-header of the sections: nothing to open into.
        compare(shape(MenuEntries.menuFolderMenu({ appCount: 1, canOpen: false }, t)), "launchAll editMenu")
        compare(shape(MenuEntries.emptyAreaMenu(t)), "createFolder")
    }

    function test_runnerMenu() {
        // KRunner's indices: an empty action sat between them.
        const actions = [{ text: "Copy", icon: "edit-copy", index: 0 }, { text: "Open", icon: "", index: 2 }]
        const rows = MenuEntries.runnerMenu({ canFavorite: true, isFavorite: false, actions: actions }, t)
        compare(shape(rows), "favorite --- runnerAction runnerAction")
        compare(rows[3].arg, 2, "KRunner's index, not the shown position")
        compare(shape(MenuEntries.runnerMenu({ canFavorite: true, isFavorite: true, actions: [] }, t)), "favorite")
        compare(shape(MenuEntries.runnerMenu({ canFavorite: false, isFavorite: false, actions: actions }, t)),
                "runnerAction runnerAction")
        compare(MenuEntries.runnerMenu({ canFavorite: false, isFavorite: false, actions: [] }, t).length, 0)
    }

    // The unnamed folder's and activity's fallback words carry a context
    // (review 2026-12-14, F17-GLM).
    function test_fallbackNamesHaveAContext() {
        const tc = ({ i18ndcp: t.i18ndcp,
                      i18ndc: (domain, context, text) => context.length > 0 ? "[" + text + "]" : text })
        const folders = MenuEntries.folderTarget({ folders: [{ id: "f", name: "" }], currentFolderId: "" }, tc)
        compare(folders.subActions[0].text, "[Folder]")
        const acts = MenuEntries.activityTarget({ activities: [{ id: "a", name: "" }], linkedActivities: [], isFavorite: true }, tc)
        compare(acts.subActions[2].text, "[Activity]")
    }

    function test_categoryAndHeaderMenus() {
        const cat = MenuEntries.categoryMenu({ categoryName: "R&D" }, t)
        compare(cat[0].text, "Edit \"R&&D\" in Menu Editor…")
        compare(shape(cat), "editCategory editMenu")
        const header = MenuEntries.headerMenu({ builtIn: [{ id: "lock", text: "Lock & Leave", icon: "lock" }],
                                                custom: [{ text: "A&B", icon: "" }] })
        compare(shape(header), "builtIn custom")
        compare(header[0].arg, "lock")
        compare(header[0].text, "Lock && Leave", "a built-in text is plain too")
        compare(header[1].arg, 0)
        compare(header[1].text, "A&&B")
    }

    // Every word of every menu is translated with a context - KDE's
    // "@action:inmenu" for an entry, "@title:menu" for a submenu, the
    // translator's one hint which kind of text it is (review 2026-12-15,
    // E8-SO). Without one it reads "NO CONTEXT".
    function test_everyMenuWordHasAContext() {
        const marked = (context, text) => (context && context.length > 0 ? "" : "NO CONTEXT ") + text
        const tc = ({
            i18ndc: (domain, context, text, ...args) => marked(context, text),
            i18ndcp: (domain, context, one, many, n) => marked(context, one)
        })
        const texts = []
        const walk = rows => {
            for (const r of rows) {
                if (r.text !== undefined)
                    texts.push(r.text)
                if (r.subActions)
                    walk(r.subActions)
            }
        }
        for (const flag of [false, true]) {
            const app = { jumpActions: [], isFavorite: flag, favoritesLocked: false, inFolder: true, canSelect: true,
                          isSelected: flag, canPin: true, canAddToDesktop: true, canEdit: true, canDiscover: true,
                          isHidden: flag, canAddToFolder: true, folders: [{ id: "f", name: "" }], currentFolderId: "",
                          activities: [{ id: "a", name: "" }, { id: "b", name: "B" }], linkedActivities: [] }
            walk(MenuEntries.appMenu(app, tc))
            walk(MenuEntries.selectionMenu({ count: 2, favoriteCount: flag ? 1 : 0, favoritesLocked: false, canPin: true,
                                             canAddToDesktop: true, canAddToFolder: true, folders: [], files: 2,
                                             canCopyPaths: true }, tc))
            walk(MenuEntries.favoritesFolderMenu({ memberCount: 2, isGlobal: flag, activities: [{}, {}] }, tc))
            walk(MenuEntries.menuFolderMenu({ appCount: flag ? 2 : 0, canOpen: true }, tc))
            walk(MenuEntries.runnerMenu({ canFavorite: true, isFavorite: flag, actions: [] }, tc))
        }
        walk(MenuEntries.emptyAreaMenu(tc))
        walk(MenuEntries.categoryMenu({ categoryName: "Games" }, tc))
        verify(texts.length > 20, texts.length)
        for (const text of texts)
            verify(!text.startsWith("NO CONTEXT"), text)
    }
}
