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
                        : r.type === "section" ? "## " + r.text
                        : r.subActions ? "[" + r.text + ": " + shape(r.subActions) + "]"
                        : r.id).join(" ")
    }

    function app(extra) {
        return Object.assign({
            jumpActions: [], isFavorite: false, favoritesLocked: false, inFolder: false,
            canSelect: false, isSelected: false, canPin: false, canAddToDesktop: false, canEdit: true,
            canDiscover: false, canHide: true, isHidden: false, canAddToFolder: false, folders: [],
            currentFolderId: "", activities: [], linkedActivities: []
        }, extra || {})
    }

    // A tab or newline in a .desktop action's name is no shortcut column.
    function test_controlCharactersAreFolded() {
        const rows = MenuEntries.appMenu(app({ jumpActions: [{ name: "x", text: "Open\tCtrl+Alt+Del\nNow", icon: "" }] }), t)
        compare(rows[0].text, "Open Ctrl+Alt+Del Now")
    }

    // Hide that cannot be yet - a favourite's - is there, greyed out.
    function test_aHideThatCannotBeIsGreyedOut() {
        verify(MenuEntries.appMenu(app({}), t).find(r => r.id === "hide").enabled)
        verify(!MenuEntries.appMenu(app({ hideEnabled: false }), t).find(r => r.id === "hide").enabled)
    }

    // A document favourite: no app to edit ("Edit Application" handed
    // kmenuedit its path), nor to hide - only an app is hidden.
    function test_aDocumentHasNoEditOrHideEntry() {
        compare(shape(MenuEntries.appMenu(app({ canEdit: false, canHide: false, isFile: true }), t)), "favorite --- properties")
    }

    // An app by its .desktop file outside the menu: its properties, and
    // it is hidden as an app.
    function test_anAppFileHasProperties() {
        compare(shape(MenuEntries.appMenu(app({ canEdit: false, appFile: true }), t)), "favorite --- properties hide")
    }

    // In blocks: what the app is in (favourites), what it does, and
    // hiding it last.
    function test_appMenuShortest() {
        compare(shape(MenuEntries.appMenu(app(), t)), "favorite --- edit --- hide")
    }

    // The favourites switched off (General - Features): none of their rows,
    // for one app or a selection, and no heading over the menu's rows.
    function test_noFavoriteRowsWhenSwitchedOff() {
        compare(shape(MenuEntries.appMenu(app({ favorites: false, isFavorite: true, inFolder: true, canAddToFolder: true,
                                                activities: [{ id: "a", name: "A" }, { id: "b", name: "B" }] }), t)),
                "edit --- hide")
        compare(shape(MenuEntries.selectionMenu({ favorites: false, count: 3, favoriteCount: 1, canAddToFolder: true, folders: [],
                                                  canPin: false, canAddToDesktop: false }, t)),
                "launch --- copyPaths hide --- selection")
        const withMenu = MenuEntries.appMenu(app({ favorites: false, menu: { from: "", scope: "", groups: menuGroups, places: [], rootName: "" } }), t)
        verify(!withMenu.some(r => r.type === "section"), "no heading without the favourites' block")
    }

    function test_appMenuEverything() {
        const rows = MenuEntries.appMenu(app({
            jumpActions: [{ name: "new", text: "New Window", icon: "" }],
            inFolder: true, canSelect: true, canPin: true, canAddToDesktop: true, canDiscover: true,
            canAddToFolder: true, folders: [{ id: "f1", name: "Games" }],
            activities: [{ id: "a1", name: "Work" }, { id: "a2", name: "Home" }]
        }), t)
        compare(shape(rows), "jumpAction --- favorite removeFromFolder [Add to Favorites Group: addToFolder --- newFolder]"
                + " [Show in Favorites: allActivities --- activity activity]"
                + " --- selection pin addToDesktop edit discover --- hide")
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
        compare(rows[2].text, "Remove from Selection")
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
        compare(sub[1].text, "Group", "an unnamed one")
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
        compare(shape(rows), "addFavorites removeFavorites [Add to Favorites Group: newFolder]"
                + " --- launch pin --- copyPaths hide --- selection")
        compare(rows[0].text, "Add 2 to Favorites")
        compare(rows[1].text, "Remove 1 from Favorites")
        compare(rows[4].text, "Launch 3 applications")
        compare(shape(MenuEntries.selectionMenu(Object.assign({}, base, { favoriteCount: 3, canPin: false, canAddToFolder: false }), t)),
                "removeFavorites --- launch --- copyPaths hide --- selection")
        // The file rows count the apps with a .desktop file, and leave when
        // there is none.
        const files = MenuEntries.selectionMenu(Object.assign({}, base, { fileCount: 2, canAddToDesktop: true }), t)
        compare(files.find(r => r.id === "pin").text, "Pin 2 to Task Manager")
        compare(files.find(r => r.id === "addToDesktop").text, "Add 2 to Desktop")
        compare(files.find(r => r.id === "copyPaths").text, "Copy 2 paths")
        compare(shape(MenuEntries.selectionMenu(Object.assign({}, base, { fileCount: 0, canAddToFolder: false }), t)),
                "addFavorites removeFavorites --- launch --- hide --- selection")
        // Only its apps are hidden, not its files or links: counted so, and
        // gone with none; those that cannot be yet (favourites) not counted,
        // and with none of them, greyed out.
        const hideOf = extra => MenuEntries.selectionMenu(Object.assign({}, base, extra), t).find(r => r.id === "hide")
        compare(hideOf({ appCount: 3, hideCount: 2 }).text, "Hide 2 applications")
        verify(hideOf({ appCount: 3, hideCount: 2 }).enabled)
        verify(!hideOf({ appCount: 0, hideCount: 0 }), "no app")
        compare(hideOf({ appCount: 2, hideCount: 0 }).text, "Hide 2 applications")
        verify(!hideOf({ appCount: 2, hideCount: 0 }).enabled, "favourites only")
    }

    // The menu's categories (docs/menu-editing.md), apart from the
    // favourites under their own headings: "Move to Category" / "Add to
    // Category" every category nested as the menu - the one the app is in
    // off, Lost & Found left out; "Remove from This Category" and "Also In"
    // while it is in another too.
    readonly property var menuGroups: [{ path: "Games/", name: "Spiele", depth: 1, takesApps: true },
                                       { path: "Games/Arcade/", name: "Arcade", depth: 2, takesApps: true },
                                       { path: "Games/Arcade/Retro/", name: "Retro", depth: 3, takesApps: true },
                                       { path: "Office/", name: "Büro & Co", depth: 1, takesApps: true },
                                       { path: "Lost/", name: "Lost & Found", depth: 1, takesApps: false }]
    function test_menuMoveAndCopy() {
        const rows = MenuEntries.appMenu(app({ menu: { from: "Games/", groups: menuGroups, places: ["Games/"], rootName: "Other" } }), t)
        compare(shape(rows), "## Favorites favorite ## Application Menu"
                + " [Move to Category: [Spiele: menuMove --- [Arcade: menuMove --- menuMove]] menuMove]"
                + " [Add to Category: [Spiele: menuCopy --- [Arcade: menuCopy --- menuCopy]] menuCopy] --- edit --- hide")
        const move = rows.find(r => r.text === "Move to Category").subActions
        compare(move.map(r => r.text), ["Spiele", "Büro && Co"], "by name, nested; & is not a shortcut")
        const games = move[0].subActions
        compare(games[0].arg, "Games/", "a category with others inside: itself first")
        verify(!games[0].enabled, "where it is now: off")
        const arcade = games[2].subActions
        compare(arcade.map(r => r.arg), ["Games/Arcade/", undefined, "Games/Arcade/Retro/"])
        verify(arcade[2].enabled)
        compare(move[1].arg, "Office/")
        // Without the menu being arranged: none of it, and no headings.
        compare(shape(MenuEntries.appMenu(app(), t)), "favorite --- edit --- hide")
    }
    function test_menuAlsoIn() {
        const rows = MenuEntries.appMenu(app({ menu: { from: "Games/Arcade/", groups: menuGroups, places: ["", "Games/Arcade/", "Games/"], rootName: "Other" } }), t)
        verify(shape(rows).indexOf(" menuRemove [Also In: openMenuGroup openMenuGroup] --- edit") > 0, shape(rows))
        compare(rows.find(r => r.id === "menuRemove").text, "Remove from This Category")
        const also = rows.find(r => r.text === "Also In").subActions
        compare(also.map(r => r.text), ["Other", "Spiele"])
        compare(also.map(r => r.arg), ["", "Games/"])
    }
    // Shown where its category is not one - under "All apps" or a tab, in
    // several there: added, not moved (out of which?); where it is listed,
    // to go there; Add to Category off where it is already.
    function test_menuFromNowhere() {
        const rows = MenuEntries.appMenu(app({ menu: { from: null, groups: menuGroups, places: ["Games/Arcade/", "Office/"], rootName: "Other" } }), t)
        verify(shape(rows).indexOf("menuMove") < 0, "no move")
        verify(shape(rows).indexOf("menuRemove") < 0, "nothing to remove from")
        const listed = rows.find(r => r.text === "Listed In").subActions
        compare(listed.map(r => r.arg), ["Games/Arcade/", "Office/"])
        compare(listed.map(r => r.text), ["Spiele › Arcade", "Büro && Co"])
        const add = rows.find(r => r.text === "Add to Category").subActions
        compare(add[0].subActions[0].enabled, true, "Spiele: not in it")
        compare(add[0].subActions[2].subActions[0].enabled, false, "Arcade: in it already")
        compare(add[1].enabled, false, "Office: in it already")
        verify(shape(rows).indexOf("menuMoveAll") < 0, "no scope given: not offered")
        // Shown where it is in both: moved out of both, said outright.
        const all = MenuEntries.appMenu(app({ menu: { from: null, scope: "", groups: menuGroups, places: ["Games/Arcade/", "Office/"], rootName: "Other" } }), t)
        const moveAll = all.find(r => r.text === "Move from All 2 Categories to")
        verify(moveAll, shape(all))
        compare(moveAll.subActions[0].subActions[0].id, "menuMoveAll")
        verify(moveAll.subActions[1].enabled, "into one of them too: there alone")
        const beforeAdd = all.indexOf(moveAll) < all.findIndex(r => r.text === "Add to Category")
        verify(beforeAdd, "first, as Move to Category stands")
        // Under a tab with one of them: not several there.
        const one = MenuEntries.appMenu(app({ menu: { from: null, scope: "Office/", groups: menuGroups, places: ["Games/Arcade/", "Office/"], rootName: "Other" } }), t)
        verify(shape(one).indexOf("menuMoveAll") < 0)
        // Where it is known, Add is off there too.
        const known = MenuEntries.appMenu(app({ menu: { from: "Games/", groups: menuGroups, places: ["Games/"], rootName: "Other" } }), t)
        compare(known.find(r => r.text === "Add to Category").subActions[0].subActions[0].enabled, false)
    }
    // A category inside another reads as the language says it - a
    // right-to-left one turns it round (" › " was hard-coded).
    function test_aNestedCategorysNameIsTranslated() {
        const rtl = ({ i18ndcp: t.i18ndcp,
                       i18ndc: (domain, context, text, ...args) => text === "%1 › %2" ? args[1] + " ‹ " + args[0] : t.i18ndc(domain, context, text, ...args) })
        const rows = MenuEntries.appMenu(app({ menu: { from: "Office/", groups: menuGroups, places: ["Office/", "Games/Arcade/"], rootName: "Other" } }), rtl)
        compare(rows.find(r => r.text === "Also In").subActions[0].text, "Arcade ‹ Spiele")
    }
    function test_menuSelection() {
        const base = { count: 3, favoriteCount: 0, favoritesLocked: false, canPin: false, canAddToDesktop: false,
                       canAddToFolder: false, folders: [], fileCount: 0,
                       menu: { from: "Games/", groups: menuGroups, places: [], rootName: "Other" } }
        const rows = MenuEntries.selectionMenu(base, t)
        compare(shape(rows).replace(/\[Spiele: [^\]]*\]\]/g, "[Spiele]"),
                "## Favorites addFavorites ## Application Menu [Move 3 to Category: [Spiele] menuMove]"
                + " [Add 3 to Category: [Spiele] menuCopy] --- launch --- hide --- selection")
    }

    // A group of the menu, arranged in AppGrid: its edits, "Move to" every
    // group but itself and those inside it, "Top Level" for one that is not
    // a category, its parent off; one of one's own has no default.
    function test_menuGroupEdits() {
        const edit = { path: "Games/Arcade/", groups: menuGroups, own: false }
        const rows = MenuEntries.menuFolderMenu({ appCount: 1, edit: edit }, t)
        compare(shape(rows), "openFolder launchAll --- editGroup [Move to: moveGroup --- moveGroup moveGroup moveGroup] sortGroup newGroup"
                + " --- restoreGroup deleteGroup --- editMenu")
        compare(rows.map(r => r.text).filter(x => x), ["Open Category", "Launch 1 App", "Edit Category…", "Move to", "Sort A–Z", "New Category Inside…",
                                                       "Restore Default…", "Delete Category…", "Edit in Menu Editor…"])
        const move = rows.find(r => r.text === "Move to").subActions
        compare(move.map(r => r.arg), ["", undefined, "Games/", "Office/", "Lost/"], "itself and those inside it not offered")
        compare(move.map(r => r.enabled), [true, undefined, false, true, true], "where it is now: off")
        // Unchanged: nothing to restore, so off.
        const unchanged = MenuEntries.menuFolderMenu({ appCount: 1, edit: Object.assign({}, edit, { changed: false }) }, t)
        verify(!unchanged.find(r => r.id === "restoreGroup").enabled)
        verify(rows.find(r => r.id === "restoreGroup").enabled !== false)
        const own = MenuEntries.menuFolderMenu({ appCount: 1, edit: Object.assign({}, edit, { own: true }) }, t)
        verify(shape(own).indexOf("restoreGroup") < 0)
        const lostAndFound = MenuEntries.menuFolderMenu({ appCount: 1, edit: Object.assign({}, edit, { deletable: false }) }, t)
        verify(shape(lostAndFound).indexOf("deleteGroup") < 0, "Lost & Found: no delete")
        verify(shape(lostAndFound).indexOf("editGroup") >= 0)
        // A category: no "Top Level", itself and its groups not offered.
        const category = MenuEntries.menuFolderMenu({ appCount: 1, edit: { path: "Games/", groups: menuGroups, own: false } }, t)
        compare(category.find(r => r.text === "Move to").subActions.map(r => r.arg), ["Office/", "Lost/"])
        compare(MenuEntries.menuEmptyAreaMenu(t)[0].text, "New Category…")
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
        // subtree its tile counts.
        compare(MenuEntries.menuFolderMenu({ appCount: 3 }, t)[1].text, "Launch 3 Apps")
        // A sub-header of the sections: nothing to open into.
        compare(shape(MenuEntries.menuFolderMenu({ appCount: 1, canOpen: false }, t)), "launchAll editMenu")
        compare(shape(MenuEntries.emptyAreaMenu(t)), "createFolder")
        compare(MenuEntries.emptyAreaMenu(t)[0].text, "New Group", "as Add to Favorites Group's; made at once: no ellipsis")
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

    // The unnamed folder's and activity's fallback words carry a context.
    function test_fallbackNamesHaveAContext() {
        const tc = ({ i18ndcp: t.i18ndcp,
                      i18ndc: (domain, context, text) => context.length > 0 ? "[" + text + "]" : text })
        const folders = MenuEntries.folderTarget({ folders: [{ id: "f", name: "" }], currentFolderId: "" }, tc)
        compare(folders.subActions[0].text, "[Group]")
        const acts = MenuEntries.activityTarget({ activities: [{ id: "a", name: "" }], linkedActivities: [], isFavorite: true }, tc)
        compare(acts.subActions[2].text, "[Activity]")
    }

    function test_categoryAndHeaderMenus() {
        const cat = MenuEntries.categoryMenu({ categoryName: "R&D" }, t)
        compare(cat[0].text, "Edit “R&&D” in Menu Editor…")
        compare(shape(cat), "editCategory editMenu")
        // Arranged here: its edits first, Move Left / Right along the bar.
        const tab = MenuEntries.categoryMenu({ categoryName: "Games", edit: { path: "Games/", groups: menuGroups, own: true,
                                                                              left: false, right: true } }, t)
        compare(shape(tab).replace(/\[Move to: [^\]]*\]/, "[Move to]"),
                "editGroup moveLeft moveRight [Move to] sortGroup newGroup --- deleteGroup --- editMenu", "arranged: Edit Category, not the Menu Editor's row too")
        verify(!tab[1].enabled, "the first tab: not left")
        verify(tab[2].enabled)
        // A tile has no Left / Right.
        verify(shape(MenuEntries.menuFolderMenu({ appCount: 1, edit: { path: "Games/", groups: menuGroups } }, t)).indexOf("moveLeft") < 0)
        const header = MenuEntries.headerMenu([{ id: "lock", text: "Lock & Leave", icon: "lock" }, { id: "custom-1", text: "A&B", icon: "" }])
        compare(shape(header), "header header")
        compare(header[0].arg, "lock")
        compare(header[0].text, "Lock && Leave", "a built-in text is plain too")
        compare(header[1].arg, "custom-1")
        compare(header[1].text, "A&&B")
    }

    // Every word of every menu is translated with a context - KDE's
    // "@action:inmenu" for an entry, "@title:menu" for a submenu, the
    // translator's one hint which kind of text it is. Without one it reads
    // "NO CONTEXT".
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
                                             canAddToDesktop: true, canAddToFolder: true, folders: [], fileCount: 2 }, tc))
            walk(MenuEntries.favoritesFolderMenu({ memberCount: 2, isGlobal: flag, enableActivities: true }, tc))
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
