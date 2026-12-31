/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    What the launcher's context menus hold (#209). Each menu is a function
    from what it is opened for to a list of entries, which ActionMenu shows
    as a native Plasma menu (a QMenu, as Kickoff's) and which reports only the
    id of the entry chosen; the menu's owner does what the id says, in one
    place. Pure: the rows, their order and their state are tested without a
    window (tst_MenuEntries).

    An entry is one of:
      { id, text, icon, enabled, checkable, checked, arg }  an action; arg
                                                             says which one
                                                             of a list
      { type: "separator" }
      { text, icon, subActions: [entries] }                 a submenu

    Text from outside - an app's or a folder's name, an activity's, a
    runner's action - goes through plain(): in a QMenu "&" marks a shortcut.

    The translation functions come in as `t` ({ i18ndc, i18ndcp }) - a
    .pragma library has no i18n of its own - and are called by those names,
    so scripts/Messages.sh extracts the strings from here. Every word has
    its context, as KDE asks: "@action:inmenu" for an entry, "@title:menu"
    for a submenu, "@option:check" for a checkable one.
*/

.pragma library

const domain = "dev.xarbit.appgrid"

// Text shown as it is: "&" is a QMenu shortcut marker otherwise, and a tab
// starts its shortcut column - a .desktop action's name could show a
// shortcut no key performs.
function plain(text) {
    return String(text === undefined || text === null ? "" : text).replace(/&/g, "&&").replace(/[\t\n\r]/g, " ")
}

function action(id, text, icon, extra) {
    return Object.assign({ id: id, text: text, icon: icon || "", enabled: true, checkable: false, checked: false, arg: null },
                         extra || {})
}

function separator() {
    return { type: "separator" }
}

// A heading between the rows: what the rows under it act on.
function section(text) {
    return { type: "section", text: text }
}

// @p blocks joined into one menu: empty ones dropped, a separator between
// the others - or the block's heading, where it has one ({ heading, rows }).
function joined(blocks) {
    const rows = []
    for (const b of blocks) {
        const block = Array.isArray(b) ? { rows: b } : b
        if (block.rows.length === 0)
            continue
        if (block.heading)
            rows.push(section(block.heading))
        else if (rows.length > 0)
            rows.push(separator())
        block.rows.forEach(r => rows.push(r))
    }
    return rows
}

// "Add to Folder": the folders (one the app is already in is disabled - it
// can be moved to another, not re-added) and a new folder (#18).
// @p s: { folders: [{ id, name }], currentFolderId }
function folderTarget(s, t) {
    const rows = s.folders.map(f => action("addToFolder", f.name ? plain(f.name) : t.i18ndc(domain, "@item:inmenu a favourites group that has no name", "Group"), "folder",
                                           { arg: f.id, enabled: f.id !== s.currentFolderId }))
    if (rows.length > 0)
        rows.push(separator())
    rows.push(action("newFolder", t.i18ndc(domain, "@action:inmenu", "New Group"), "folder-new"))
    return { text: t.i18ndc(domain, "@title:menu", "Add to Favorites Group"), icon: "folder", subActions: rows }
}

// A group of the menu as its path reads: "Games › Arcade" - two groups of
// one name in different places stay apart. @p groups: MenuTreeModel's
// groups(); @p rootName: what the root's apps are under ("Other").
function menuGroupLabel(groups, path, rootName, t) {
    if (!path)
        return plain(rootName)
    const names = []
    let at = ""
    for (const part of path.split("/").filter(p => p.length > 0)) {
        at += part + "/"
        const group = groups.find(g => g.path === at)
        names.push(group && group.name ? group.name : part)
    }
    // A category inside another, as the language reads it.
    return plain(names.reduce((outer, inner) => t.i18ndc(domain, "@item %1 a category, %2 one inside it", "%1 › %2", outer, inner)))
}

// The menu's categories as a tree of rows, as they nest: a category with
// categories inside is a submenu, itself first in it. @p rowOf(group) its
// row, or null to leave it out with those inside it.
function menuGroupTree(groups, rowOf, parent) {
    const at = parent || ""
    const rows = []
    for (const g of groups) {
        const inside = g.path.slice(at.length)
        if (g.path.indexOf(at) !== 0 || inside.length === 0 || inside.indexOf("/") !== inside.length - 1)
            continue
        const row = rowOf(g)
        if (!row)
            continue
        const children = menuGroupTree(groups, rowOf, g.path)
        rows.push(children.length === 0 ? row
                  : { text: row.text, icon: "folder", subActions: [row, separator()].concat(children) })
    }
    return rows
}

// "Move to Category" / "Add to Category" (docs/menu-editing.md): every
// category, nested as the menu; @p off those where it is already (off);
// none that takes no app (Lost & Found: one moved in would leave the menu).
// @p s: { groups }; @p id: the row's id, its arg the category's path.
function menuGroupTarget(s, t, id, title, icon, off) {
    const rows = menuGroupTree(s.groups, g => g.takesApps
        ? action(id, plain(g.name), "folder", { arg: g.path, enabled: off.indexOf(g.path) < 0 }) : null)
    return { text: title, icon: icon, subActions: rows }
}

// The menu's edits of an app or a selection, while its categories are
// arranged in AppGrid. @p m: { from, groups, places, rootName, count }:
// from the category it is shown in - null where that is not one (an app
// in several categories under "All apps" or a tab): then it cannot be
// moved (out of which?), only added, and where it is is listed.
function menuAppRows(m, t) {
    const several = m.count > 1
    const known = m.from !== null && m.from !== undefined
    const places = m.places || []
    const rows = []
    if (known)
        rows.push(menuGroupTarget(m, t, "menuMove", several ? t.i18ndcp(domain, "@title:menu", "Move %1 to Category", "Move %1 to Category", m.count)
                                                             : t.i18ndc(domain, "@title:menu", "Move to Category"), "go-jump", [m.from]))
    rows.push(menuGroupTarget(m, t, "menuCopy", several ? t.i18ndcp(domain, "@title:menu", "Add %1 to Category", "Add %1 to Category", m.count)
                                                         : t.i18ndc(domain, "@title:menu", "Add to Category"), "list-add",
                              known ? places.concat([m.from]) : places))
    const open = paths => paths.map(p => action("openMenuGroup", menuGroupLabel(m.groups, p, m.rootName, t), "folder-open", { arg: p }))
    if (several)
        return rows
    if (!known) {
        // In several where it is shown: moved out of all of them, said
        // outright - there, it is then in the one chosen alone.
        const under = m.scope === null || m.scope === undefined ? [] : places.filter(p => p.indexOf(m.scope) === 0)
        if (under.length > 1)
            rows.splice(0, 0, menuGroupTarget(m, t, "menuMoveAll", t.i18ndcp(domain, "@title:menu an app in several categories, moved to one; %1 is never 1",
                                                                             "Move from %1 Category to", "Move from All %1 Categories to", under.length),
                                              "go-jump", []))
        // Where it is, to go there - and move it from there.
        if (places.length > 0)
            rows.push({ text: t.i18ndc(domain, "@title:menu the categories an app is in", "Listed In"), icon: "folder-open", subActions: open(places) })
        return rows
    }
    // In another category too: out of this one, and where else it is.
    const elsewhere = places.filter(p => p !== m.from)
    if (elsewhere.length > 0) {
        rows.push(action("menuRemove", t.i18ndc(domain, "@action:inmenu", "Remove from This Category"), "folder-remove"))
        rows.push({ text: t.i18ndc(domain, "@title:menu", "Also In"), icon: "folder-open", subActions: open(elsewhere) })
    }
    return rows
}

// "Show in Favorites": the activities the favourite shows in. All of them is
// the empty set; a non-favourite shows nothing checked.
// @p s: { activities: [{ id, name }], linkedActivities: [ids], isFavorite }
function activityTarget(s, t) {
    const global = s.isFavorite && s.linkedActivities.length === 0
    const rows = [action("allActivities", t.i18ndc(domain, "@option:check", "On All Activities"), "", { checkable: true, checked: global }),
                  separator()]
    for (const a of s.activities) {
        rows.push(action("activity", a.name ? plain(a.name) : t.i18ndc(domain, "@item:inmenu a Plasma activity that has no name", "Activity"), "",
                         { arg: a.id, checkable: true, checked: !global && s.linkedActivities.indexOf(a.id) >= 0 }))
    }
    return { text: t.i18ndc(domain, "@title:menu", "Show in Favorites"), icon: "activities", subActions: rows }
}

// The set of activities after toggling @p activityId: from all (or a
// non-favourite) the first pick narrows to that one; clearing the last one
// falls back to all (the empty set).
function toggledActivities(linkedActivities, isFavorite, activityId) {
    const global = isFavorite && linkedActivities.length === 0
    const set = global ? [] : linkedActivities.slice()
    const i = set.indexOf(activityId)
    if (i >= 0)
        set.splice(i, 1)
    else
        set.push(activityId)
    return set
}

// The applications a file opens with, as a submenu (Kicker's file menu
// lists them inline: here as the other targets, a submenu).
function openWithTarget(s, t) {
    const rows = s.openWith.map(app => action("openWith", plain(app.name), app.icon, { arg: app.entryPath }))
    return { text: t.i18ndc(domain, "@title:menu", "Open With"), icon: "document-open", subActions: rows }
}

// One app - or a file favourite (isFile: "Open With" and "Properties"), or
// an app by its .desktop file outside the menu (appFile: "Properties", not
// "Edit Application": no menu entry to edit).
// @p s: { jumpActions: [{ name, text, icon }], isFavorite, favoritesLocked,
//         inFolder, canSelect, isSelected, canPin, canAddToDesktop, canEdit,
//         canDiscover, canHide, hideEnabled, isHidden, canAddToFolder,
//         folders, currentFolderId,
//         activities (shown when more than one), linkedActivities,
//         isFile, openWith: [{ name, icon, entryPath }],
//         canForget (opened on the recents row),
//         menu (the menu's groups, while arranged in AppGrid: menuAppRows),
//         favorites (false: switched off - none of their rows) }
function appMenu(s, t) {
    const top = []
    if (s.isFile && s.openWith && s.openWith.length > 0)
        top.push(openWithTarget(s, t))
    for (const a of s.jumpActions)
        top.push(action("jumpAction", plain(a.text), a.icon, { arg: a.name }))
    // arg: what the row said when shown - not a toggle of whatever is true
    // when it is chosen.
    const favorites = s.favorites === false ? [] : favoriteRows(s, t)
    const menu = s.menu ? menuAppRows(Object.assign({ count: 1 }, s.menu), t) : []
    // What it does: selected with others, pinned, edited.
    const app = !s.canSelect ? [] : [action("selection", s.isSelected ? t.i18ndc(domain, "@action:inmenu", "Remove from Selection") : t.i18ndc(domain, "@action:inmenu", "Add to Selection"),
                                            s.isSelected ? "edit-select-none" : "edit-select-all")]
    if (s.canPin)
        app.push(action("pin", t.i18ndc(domain, "@action:inmenu", "Pin to Task Manager"), "pin"))
    if (s.canAddToDesktop)
        app.push(action("addToDesktop", t.i18ndc(domain, "@action:inmenu", "Add to Desktop"), "desktop"))
    // Not for a document favourite: kmenuedit got its path.
    if (s.canEdit)
        app.push(action("edit", t.i18ndc(domain, "@action:inmenu", "Edit Application"), "document-edit"))
    if (s.canDiscover)
        app.push(action("discover", t.i18ndc(domain, "@action:inmenu", "Manage in Discover…"), "plasmadiscover"))
    const end = []
    if (s.isFile || s.appFile)
        end.push(action("properties", t.i18ndc(domain, "@action:inmenu", "Properties"), "document-properties"))
    // Only an app is hidden, not a file or a link favourite; greyed out
    // while it cannot be yet (a favourite: removed from them first).
    if (s.canHide)
        end.push(action("hide", s.isHidden ? t.i18ndc(domain, "@action:inmenu", "Unhide Application") : t.i18ndc(domain, "@action:inmenu", "Hide Application"),
                        s.isHidden ? "view-visible" : "view-hidden", { enabled: s.hideEnabled !== false }))
    // On the recents row: its use forgotten in KActivities, as in Kickoff
    // (#242).
    const forget = !s.canForget ? [] : [action("forget", t.i18ndc(domain, "@action:inmenu", "Forget Application"), "edit-clear-history"),
                                         action("forgetAll", t.i18ndc(domain, "@action:inmenu", "Forget All Applications"), "edit-clear-history")]
    return joined([top].concat(headedBlocks(favorites, menu, t), [app, end, forget]))
}

// An app's favourite rows: in or out, its group, its activities.
function favoriteRows(s, t) {
    const rows = [action("favorite", s.isFavorite ? t.i18ndc(domain, "@action:inmenu", "Remove from Favorites") : t.i18ndc(domain, "@action:inmenu", "Add to Favorites"),
                         s.isFavorite ? "bookmark-remove" : "bookmark-new", { enabled: !s.favoritesLocked, arg: s.isFavorite ? "remove" : "add" })]
    if (s.inFolder)
        rows.push(action("removeFromFolder", t.i18ndc(domain, "@action:inmenu", "Remove from Group"), "folder-remove"))
    if (s.canAddToFolder)
        rows.push(folderTarget(s, t))
    if (s.activities.length > 1)
        rows.push(activityTarget(s, t))
    return rows
}

// The favourites' rows and the menu's, apart: while the menu's categories
// are edited here too, each under its heading - "Remove from Group" and
// "Remove from This Category" act on different things.
function headedBlocks(favorites, menu, t) {
    if (menu.length === 0)
        return [favorites]
    if (favorites.length === 0)
        return [menu]
    return [{ heading: t.i18ndc(domain, "@title:menu a section of a menu: the favourites' entries", "Favorites"), rows: favorites },
            { heading: t.i18ndc(domain, "@title:menu a section of a menu: the application menu's entries", "Application Menu"), rows: menu }]
}

// A multi-selection of @p s.count apps, @p s.favoriteCount of them favourites.
// @p s: { count, favoriteCount, favoritesLocked, canPin, canAddToDesktop,
//         canAddToFolder, folders, menu (as appMenu's), favorites (as
//         appMenu's), appCount (its apps: files and links are not hidden;
//         none in the favourites tab's grid), hideCount (those of them that can be:
//         no favourite - the row greyed out with none) }
function selectionMenu(s, t) {
    const favorites = s.favorites === false ? [] : selectionFavoriteRows(s, t)
    const menu = s.menu ? menuAppRows(Object.assign({ count: s.count }, s.menu), t) : []
    // Pin, Add to Desktop and Copy Paths act on the selected apps that have
    // a .desktop file, so they count those - "Pin 3" pinned 2 when a
    // selected favourite had none.
    const files = s.fileCount === undefined ? s.count : s.fileCount
    const apps = [action("launch", t.i18ndcp(domain, "@action:inmenu", "Launch %1 application", "Launch %1 applications", s.count), "system-run")]
    if (s.canPin && files > 0)
        apps.push(action("pin", t.i18ndcp(domain, "@action:inmenu", "Pin %1 to Task Manager", "Pin %1 to Task Manager", files), "pin"))
    if (s.canAddToDesktop && files > 0)
        apps.push(action("addToDesktop", t.i18ndcp(domain, "@action:inmenu", "Add %1 to Desktop", "Add %1 to Desktop", files), "desktop"))
    const end = []
    if (files > 0)
        end.push(action("copyPaths", t.i18ndcp(domain, "@action:inmenu", "Copy %1 path", "Copy %1 paths", files), "edit-copy"))
    const appCount = s.appCount === undefined ? s.count : s.appCount
    const hides = s.hideCount === undefined ? appCount : s.hideCount
    if (appCount > 0)
        end.push(action("hide", t.i18ndcp(domain, "@action:inmenu", "Hide %1 application", "Hide %1 applications", hides > 0 ? hides : appCount), "view-hidden",
                        { enabled: hides > 0 }))
    const selection = [action("selection", t.i18ndc(domain, "@action:inmenu", "Remove from Selection"), "edit-select-none")]
    return joined(headedBlocks(favorites, menu, t).concat([apps, end, selection]))
}

// A selection's favourite rows: add the others, remove the favourites, a group.
function selectionFavoriteRows(s, t) {
    const nonFavorites = s.count - s.favoriteCount
    const rows = []
    if (nonFavorites > 0)
        rows.push(action("addFavorites", t.i18ndcp(domain, "@action:inmenu", "Add %1 to Favorites", "Add %1 to Favorites", nonFavorites), "bookmark-new",
                         { enabled: !s.favoritesLocked }))
    if (s.favoriteCount > 0)
        rows.push(action("removeFavorites", t.i18ndcp(domain, "@action:inmenu", "Remove %1 from Favorites", "Remove %1 from Favorites", s.favoriteCount),
                         "bookmark-remove", { enabled: !s.favoritesLocked }))
    if (s.canAddToFolder)
        rows.push(folderTarget({ folders: s.folders, currentFolderId: "" }, t))
    return rows
}

// A favourites group (#18; "folder" in the code).
// @p s: { memberCount, enableActivities, isGlobal }
function favoritesFolderMenu(s, t) {
    const rows = [action("openFolder", t.i18ndc(domain, "@action:inmenu", "Open Group"), "folder-open"),
                  action("launchAll", t.i18ndc(domain, "@action:inmenu", "Launch All"), "system-run", { enabled: s.memberCount > 0 }),
                  action("renameFolder", t.i18ndc(domain, "@action:inmenu", "Rename Group…"), "edit-rename")]
    if (s.enableActivities)
        rows.push(action("folderGlobal", t.i18ndc(domain, "@option:check", "Show in all activities"), "", { checkable: true, checked: s.isGlobal }))
    rows.push(separator())
    rows.push(action("ungroupFolder", t.i18ndc(domain, "@action:inmenu", "Ungroup"), "folder-remove"))
    return rows
}

// "Move to" for a group: every group but itself and those inside it - and
// "Top Level" (a category of its own), unless it is one already. Its
// parent, where it is now, is off. @p e: { path, groups }.
function menuGroupMoveTarget(e, t) {
    const parent = e.path.replace(/[^/]+\/$/, "")
    const rows = []
    if (parent !== "")
        rows.push(action("moveGroup", t.i18ndc(domain, "@item:inmenu the top of the application menu", "Top Level"), "go-top", { arg: "" }), separator())
    // Itself left out: those inside it with it (menuGroupTree).
    const tree = menuGroupTree(e.groups, g => g.path === e.path ? null
        : action("moveGroup", plain(g.name), "folder", { arg: g.path, enabled: g.path !== parent }))
    return { text: t.i18ndc(domain, "@title:menu", "Move to"), icon: "go-jump", subActions: rows.concat(tree) }
}

// A group of the system menu (#201; "folder" in the code).
// @p s: { appCount, canOpen, edit } - the apps directly in it, which
// "Launch" starts; its tile counts its subfolders' too, so the row says how
// many it launches. canOpen false (a sub-header
// of the category sections, which have no folder to open into) leaves
// "Open" out. edit, while the menu is arranged in AppGrid
// (docs/menu-editing.md): { path, groups, own } - a group of one's own has
// no default to restore.
function menuFolderMenu(s, t) {
    const launch = s.appCount > 0 ? t.i18ndcp(domain, "@action:inmenu", "Launch %1 App", "Launch %1 Apps", s.appCount) : t.i18ndc(domain, "@action:inmenu", "Launch All")
    const open = s.canOpen === false ? [] : [action("openFolder", t.i18ndc(domain, "@action:inmenu", "Open Category"), "folder-open")]
    const rows = open.concat([action("launchAll", launch, "system-run", { enabled: s.appCount > 0 })])
    if (s.edit) {
        rows.push(separator())
        categoryEditRows(s.edit, t).forEach(row => rows.push(row))
        rows.push(separator())
    }
    rows.push(action("editMenu", t.i18ndc(domain, "@action:inmenu", "Edit in Menu Editor…"), "kmenuedit"))
    return rows
}

// A category's edits, on its tile and its tab alike (docs/menu-editing.md).
// @p e: { path, groups, own, deletable, changed, left, right } - left / right, on a
// tab only: whether it can move that way along the bar.
function categoryEditRows(e, t) {
    const rows = [action("editGroup", t.i18ndc(domain, "@action:inmenu", "Edit Category…"), "document-edit")]
    if (e.left !== undefined) {
        rows.push(action("moveLeft", t.i18ndc(domain, "@action:inmenu a tab, along the category bar", "Move Left"), "go-previous", { enabled: e.left }))
        rows.push(action("moveRight", t.i18ndc(domain, "@action:inmenu a tab, along the category bar", "Move Right"), "go-next", { enabled: e.right }))
    }
    rows.push(menuGroupMoveTarget(e, t))
    rows.push(action("sortGroup", t.i18ndc(domain, "@action:inmenu", "Sort A–Z"), "view-sort-ascending"))
    // A tab's: one more on the bar; a section's or tile's: one inside it.
    // The arg: where it is made.
    rows.push(e.left !== undefined
              ? action("newGroup", t.i18ndc(domain, "@action:inmenu", "New Category…"), "folder-new", { arg: "" })
              : action("newGroup", t.i18ndc(domain, "@action:inmenu a category made inside this one", "New Category Inside…"), "folder-new", { arg: e.path }))
    rows.push(separator())
    // Off where nothing was changed: nothing to restore.
    if (!e.own)
        rows.push(action("restoreGroup", t.i18ndc(domain, "@action:inmenu", "Restore Default…"), "edit-undo", { enabled: e.changed !== false }))
    // Not Lost & Found: the apps of no category would leave the menu.
    if (e.deletable !== false)
        rows.push(action("deleteGroup", t.i18ndc(domain, "@action:inmenu", "Delete Category…"), "edit-delete"))
    return rows
}

// The empty space of a group of the menu, while arranged in AppGrid.
function menuEmptyAreaMenu(t) {
    return [action("newGroup", t.i18ndc(domain, "@action:inmenu", "New Category…"), "folder-new")]
}

// The empty space of the favourites (#18).
function emptyAreaMenu(t) {
    // No ellipsis: made at once, named "New Group" (rename after).
    return [action("createFolder", t.i18ndc(domain, "@action:inmenu", "New Group"), "folder-new")]
}

// A KRunner result: favourite it (an app's), and the runner's own actions.
// @p s: { canFavorite, isFavorite, actions: [{ text, icon, index }] }; an
// action's arg is its KRunner index, which runAction() takes.
function runnerMenu(s, t) {
    const rows = []
    if (s.canFavorite) {
        rows.push(action("favorite", s.isFavorite ? t.i18ndc(domain, "@action:inmenu", "Remove from Favorites") : t.i18ndc(domain, "@action:inmenu", "Add to Favorites"),
                         s.isFavorite ? "bookmark-remove" : "bookmark-new", { arg: s.isFavorite ? "remove" : "add" }))
        if (s.actions.length > 0)
            rows.push(separator())
    }
    s.actions.forEach(a => rows.push(action("runnerAction", plain(a.text), a.icon, { arg: a.index })))
    return rows
}

// A category tab: its edits while the menu is arranged here (s.edit, as
// categoryEditRows'), and the KDE Menu Editor for it or the whole menu.
// @p s: { categoryName, edit }
function categoryMenu(s, t) {
    const editMenu = action("editMenu", t.i18ndc(domain, "@action:inmenu", "Open Menu Editor…"), "kmenuedit")
    // Arranged here, Edit Category... does what the Menu Editor's row did:
    // one Edit fewer.
    if (s.edit)
        return joined([categoryEditRows(s.edit, t), [editMenu]])
    return [action("editCategory", t.i18ndc(domain, "@action:inmenu", "Edit “%1” in Menu Editor…", plain(s.categoryName)), "kmenuedit"), editMenu]
}

// The header's overflow menu: what does not stand in the header, in order.
// @p entries: [{ id, text, icon, checkable, checked }]; an entry's arg is
// its id.
function headerMenu(entries) {
    // Built-in texts are translations: a "&" in one is text too.
    return entries.map(a => action("header", plain(a.text), a.icon, { arg: a.id, checkable: !!a.checkable, checked: !!a.checked }))
}
