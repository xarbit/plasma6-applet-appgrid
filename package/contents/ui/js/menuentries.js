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
    for a submenu, "@option:check" for a checkable one (review 2026-12-15,
    E8-SO).
*/

.pragma library

const domain = "dev.xarbit.appgrid"

// Text shown as it is: "&" is a QMenu shortcut marker otherwise, and a tab
// starts its shortcut column - a .desktop action's name could show a
// shortcut no key performs (review 2026-12-13, E11-DS).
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

// "Add to Folder": the folders (one the app is already in is disabled - it
// can be moved to another, not re-added) and a new folder (#18).
// @p s: { folders: [{ id, name }], currentFolderId }
function folderTarget(s, t) {
    const rows = s.folders.map(f => action("addToFolder", f.name ? plain(f.name) : t.i18ndc(domain, "@item:inmenu a favourites group that has no name", "Group"), "folder",
                                           { arg: f.id, enabled: f.id !== s.currentFolderId }))
    if (rows.length > 0)
        rows.push(separator())
    rows.push(action("newFolder", t.i18ndc(domain, "@action:inmenu", "New Group…"), "folder-new"))
    return { text: t.i18ndc(domain, "@title:menu", "Add to Favorites Group"), icon: "folder", subActions: rows }
}

// A group of the menu as its path reads: "Games › Arcade" - two groups of
// one name in different places stay apart. @p groups: MenuTreeModel's
// groups(); @p rootName: what the root's apps are under ("Other").
function menuGroupLabel(groups, path, rootName) {
    if (!path)
        return plain(rootName)
    const names = []
    let at = ""
    for (const part of path.split("/").filter(p => p.length > 0)) {
        at += part + "/"
        const group = groups.find(g => g.path === at)
        names.push(group && group.name ? group.name : part)
    }
    return plain(names.join(" › "))
}

// "Move to" / "Copy to" a group of the menu (docs/menu-editing.md): every
// group, by its path; not the one the apps are in, nor one that takes no
// app (Lost & Found: one moved in would leave the menu).
// @p s: { groups, from }; @p id: the row's id, its arg the group's path.
function menuGroupTarget(s, t, id, title, icon) {
    const rows = s.groups.map(g => action(id, menuGroupLabel(s.groups, g.path, ""), "folder",
                                          { arg: g.path, enabled: g.takesApps && g.path !== s.from }))
    return { text: title, icon: icon, subActions: rows }
}

// The menu's edits of an app or a selection, while its categories are
// arranged in AppGrid. @p m: { from, groups, places, rootName, count }.
function menuAppRows(m, t) {
    const several = m.count > 1
    const rows = [menuGroupTarget(m, t, "menuMove", several ? t.i18ndcp(domain, "@title:menu", "Move %1 to", "Move %1 to", m.count)
                                                             : t.i18ndc(domain, "@title:menu", "Move to"), "go-jump"),
                  menuGroupTarget(m, t, "menuCopy", several ? t.i18ndcp(domain, "@title:menu", "Copy %1 to", "Copy %1 to", m.count)
                                                             : t.i18ndc(domain, "@title:menu", "Copy to"), "edit-copy")]
    // In another group too: out of this one, and where else it is.
    const elsewhere = (m.places || []).filter(p => p !== m.from)
    if (!several && elsewhere.length > 0) {
        rows.push(action("menuRemove", t.i18ndc(domain, "@action:inmenu", "Remove from This Group"), "folder-remove"))
        rows.push({ text: t.i18ndc(domain, "@title:menu", "Also In"), icon: "folder-open",
                    subActions: elsewhere.map(p => action("openMenuGroup", menuGroupLabel(m.groups, p, m.rootName), "folder-open", { arg: p })) })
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

// One app - or a file favourite (isFile: "Open With" and "Properties").
// @p s: { jumpActions: [{ name, text, icon }], isFavorite, favoritesLocked,
//         inFolder, canSelect, isSelected, canPin, canAddToDesktop, canEdit,
//         canDiscover, isHidden, canAddToFolder, folders, currentFolderId,
//         activities (shown when more than one), linkedActivities,
//         isFile, openWith: [{ name, icon, entryPath }],
//         canForget (opened on the recents row),
//         menu (the menu's groups, while arranged in AppGrid: menuAppRows) }
function appMenu(s, t) {
    const rows = []
    if (s.isFile && s.openWith && s.openWith.length > 0)
        rows.push(openWithTarget(s, t))
    for (const a of s.jumpActions)
        rows.push(action("jumpAction", plain(a.text), a.icon, { arg: a.name }))
    // arg: what the row said when shown - not a toggle of whatever is true
    // when it is chosen (review 2026-12-13, F28-DS).
    rows.push(action("favorite", s.isFavorite ? t.i18ndc(domain, "@action:inmenu", "Remove from Favorites") : t.i18ndc(domain, "@action:inmenu", "Add to Favorites"),
                     s.isFavorite ? "bookmark-remove" : "bookmark-new", { enabled: !s.favoritesLocked, arg: s.isFavorite ? "remove" : "add" }))
    if (s.inFolder)
        rows.push(action("removeFromFolder", t.i18ndc(domain, "@action:inmenu", "Remove from Group"), "folder-remove"))
    if (s.canSelect) {
        rows.push(action("selection", s.isSelected ? t.i18ndc(domain, "@action:inmenu", "Remove from Selection") : t.i18ndc(domain, "@action:inmenu", "Add to Selection"),
                         s.isSelected ? "edit-select-none" : "edit-select-all"))
        rows.push(separator())
    }
    if (s.canPin)
        rows.push(action("pin", t.i18ndc(domain, "@action:inmenu", "Pin to Task Manager"), "pin"))
    if (s.canAddToDesktop)
        rows.push(action("addToDesktop", t.i18ndc(domain, "@action:inmenu", "Add to Desktop"), "desktop"))
    // Not for a document favourite: kmenuedit got its path (review 2026-12-14
    // second round, F26-GLM).
    if (s.canEdit)
        rows.push(action("edit", t.i18ndc(domain, "@action:inmenu", "Edit Application"), "document-edit"))
    if (s.canDiscover)
        rows.push(action("discover", t.i18ndc(domain, "@action:inmenu", "Manage in Discover…"), "plasmadiscover"))
    if (s.canAddToFolder)
        rows.push(folderTarget(s, t))
    if (s.menu)
        menuAppRows(Object.assign({ count: 1 }, s.menu), t).forEach(row => rows.push(row))
    if (s.activities.length > 1)
        rows.push(activityTarget(s, t))
    rows.push(separator())
    if (s.isFile)
        rows.push(action("properties", t.i18ndc(domain, "@action:inmenu", "Properties"), "document-properties"))
    rows.push(action("hide", s.isHidden ? t.i18ndc(domain, "@action:inmenu", "Unhide Application") : t.i18ndc(domain, "@action:inmenu", "Hide Application"),
                     s.isHidden ? "view-visible" : "view-hidden"))
    // On the recents row: its use forgotten in KActivities, as in Kickoff
    // (#242).
    if (s.canForget) {
        rows.push(separator())
        rows.push(action("forget", t.i18ndc(domain, "@action:inmenu", "Forget Application"), "edit-clear-history"))
        rows.push(action("forgetAll", t.i18ndc(domain, "@action:inmenu", "Forget All Applications"), "edit-clear-history"))
    }
    return rows
}

// A multi-selection of @p s.count apps, @p s.favoriteCount of them favourites.
// @p s: { count, favoriteCount, favoritesLocked, canPin, canAddToDesktop,
//         canAddToFolder, folders, menu (as appMenu's) }
function selectionMenu(s, t) {
    const nonFavorites = s.count - s.favoriteCount
    const rows = []
    if (nonFavorites > 0)
        rows.push(action("addFavorites", t.i18ndcp(domain, "@action:inmenu", "Add %1 to Favorites", "Add %1 to Favorites", nonFavorites), "bookmark-new",
                         { enabled: !s.favoritesLocked }))
    if (s.favoriteCount > 0)
        rows.push(action("removeFavorites", t.i18ndcp(domain, "@action:inmenu", "Remove %1 from Favorites", "Remove %1 from Favorites", s.favoriteCount),
                         "bookmark-remove", { enabled: !s.favoritesLocked }))
    // Pin, Add to Desktop and Copy Paths act on the selected apps that have a
    // .desktop file, so they count those - "Pin 3" pinned 2 when a selected
    // favourite had none (review 2026-12-14, F23-DS).
    const files = s.fileCount === undefined ? s.count : s.fileCount
    if (s.canPin && files > 0)
        rows.push(action("pin", t.i18ndcp(domain, "@action:inmenu", "Pin %1 to Task Manager", "Pin %1 to Task Manager", files), "pin"))
    if (s.canAddToDesktop && files > 0)
        rows.push(action("addToDesktop", t.i18ndcp(domain, "@action:inmenu", "Add %1 to Desktop", "Add %1 to Desktop", files), "desktop"))
    rows.push(action("launch", t.i18ndcp(domain, "@action:inmenu", "Launch %1 application", "Launch %1 applications", s.count), "system-run"))
    if (s.canAddToFolder)
        rows.push(folderTarget({ folders: s.folders, currentFolderId: "" }, t))
    if (s.menu)
        menuAppRows(Object.assign({ count: s.count }, s.menu), t).forEach(row => rows.push(row))
    rows.push(separator())
    if (files > 0)
        rows.push(action("copyPaths", t.i18ndcp(domain, "@action:inmenu", "Copy %1 path", "Copy %1 paths", files), "edit-copy"))
    rows.push(action("hide", t.i18ndcp(domain, "@action:inmenu", "Hide %1 application", "Hide %1 applications", s.count), "view-hidden"))
    rows.push(separator())
    rows.push(action("selection", t.i18ndc(domain, "@action:inmenu", "Remove from Selection"), "edit-select-none"))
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
        rows.push(action("moveGroup", t.i18ndc(domain, "@item:inmenu the top of the application menu", "Top Level"), "go-top", { arg: "" }))
    for (const g of e.groups) {
        if (g.path.indexOf(e.path) === 0)
            continue
        rows.push(action("moveGroup", menuGroupLabel(e.groups, g.path, ""), "folder", { arg: g.path, enabled: g.path !== parent }))
    }
    return { text: t.i18ndc(domain, "@title:menu", "Move to"), icon: "go-jump", subActions: rows }
}

// A group of the system menu (#201; "folder" in the code).
// @p s: { appCount, canOpen, edit } - the apps directly in it, which
// "Launch" starts; its tile counts its subfolders' too, so the row says how
// many it launches (review 2026-12-13, A7-DS). canOpen false (a sub-header
// of the category sections, which have no folder to open into) leaves
// "Open" out. edit, while the menu is arranged in AppGrid
// (docs/menu-editing.md): { path, groups, own } - a group of one's own has
// no default to restore.
function menuFolderMenu(s, t) {
    const launch = s.appCount > 0 ? t.i18ndcp(domain, "@action:inmenu", "Launch %1 App", "Launch %1 Apps", s.appCount) : t.i18ndc(domain, "@action:inmenu", "Launch All")
    const open = s.canOpen === false ? [] : [action("openFolder", t.i18ndc(domain, "@action:inmenu", "Open Group"), "folder-open")]
    const rows = open.concat([action("launchAll", launch, "system-run", { enabled: s.appCount > 0 })])
    if (s.edit) {
        rows.push(separator())
        rows.push(action("renameGroup", t.i18ndc(domain, "@action:inmenu", "Rename…"), "edit-rename"))
        rows.push(action("groupIcon", t.i18ndc(domain, "@action:inmenu", "Change Icon…"), "preferences-desktop-icons"))
        rows.push(menuGroupMoveTarget(s.edit, t))
        rows.push(action("sortGroup", t.i18ndc(domain, "@action:inmenu", "Sort A–Z"), "view-sort-ascending"))
        rows.push(separator())
        if (!s.edit.own)
            rows.push(action("restoreGroup", t.i18ndc(domain, "@action:inmenu", "Restore Default…"), "edit-undo"))
        rows.push(action("deleteGroup", t.i18ndc(domain, "@action:inmenu", "Delete…"), "edit-delete"))
        rows.push(separator())
    }
    rows.push(action("editMenu", t.i18ndc(domain, "@action:inmenu", "Edit in Menu Editor…"), "kmenuedit"))
    return rows
}

// The empty space of a group of the menu, while arranged in AppGrid.
function menuEmptyAreaMenu(t) {
    return [action("newGroup", t.i18ndc(domain, "@action:inmenu", "New Group…"), "folder-new")]
}

// The empty space of the favourites (#18).
function emptyAreaMenu(t) {
    return [action("createFolder", t.i18ndc(domain, "@action:inmenu", "Create Group…"), "folder-new")]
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

// A category tab: edit it, or the whole menu, in the KDE Menu Editor.
// @p s: { categoryName }
function categoryMenu(s, t) {
    return [action("editCategory", t.i18ndc(domain, "@action:inmenu", "Edit \"%1\" in Menu Editor…", plain(s.categoryName)), "kmenuedit"),
            action("editMenu", t.i18ndc(domain, "@action:inmenu", "Open Menu Editor…"), "kmenuedit")]
}

// The header's overflow menu: the built-in actions placed there, then the
// user's own.
// @p s: { builtIn: [{ id, text, icon }], custom: [{ text, icon }] }; a
// custom one's arg is its index.
function headerMenu(s) {
    // Built-in texts are translations: a "&" in one is text too (review
    // 2026-12-14, F24-MI).
    return s.builtIn.map(a => action("builtIn", plain(a.text), a.icon, { arg: a.id }))
        .concat(s.custom.map((a, index) => action("custom", plain(a.text), a.icon, { arg: index })))
}
