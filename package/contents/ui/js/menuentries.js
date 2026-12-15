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

    The translation functions come in as `t` ({ i18nd, i18ndc, i18ndp }) - a
    .pragma library has no i18n of its own - and are called by those names,
    so scripts/Messages.sh extracts the strings from here.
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
    const i18nd = t.i18nd
    const rows = s.folders.map(f => action("addToFolder", f.name ? plain(f.name) : t.i18ndc(domain, "@item:inmenu a favourites folder that has no name", "Folder"), "folder",
                                           { arg: f.id, enabled: f.id !== s.currentFolderId }))
    if (rows.length > 0)
        rows.push(separator())
    rows.push(action("newFolder", i18nd(domain, "New Folder…"), "folder-new"))
    return { text: i18nd(domain, "Add to Folder"), icon: "folder", subActions: rows }
}

// "Show in Favorites": the activities the favourite shows in. All of them is
// the empty set; a non-favourite shows nothing checked.
// @p s: { activities: [{ id, name }], linkedActivities: [ids], isFavorite }
function activityTarget(s, t) {
    const i18nd = t.i18nd
    const global = s.isFavorite && s.linkedActivities.length === 0
    const rows = [action("allActivities", i18nd(domain, "On All Activities"), "", { checkable: true, checked: global }),
                  separator()]
    for (const a of s.activities) {
        rows.push(action("activity", a.name ? plain(a.name) : t.i18ndc(domain, "@item:inmenu a Plasma activity that has no name", "Activity"), "",
                         { arg: a.id, checkable: true, checked: !global && s.linkedActivities.indexOf(a.id) >= 0 }))
    }
    return { text: i18nd(domain, "Show in Favorites"), icon: "activities", subActions: rows }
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

// One app.
// @p s: { jumpActions: [{ name, text, icon }], isFavorite, favoritesLocked,
//         inFolder, canSelect, isSelected, canPin, canAddToDesktop, canEdit,
//         canDiscover, isHidden, canAddToFolder, folders, currentFolderId,
//         activities (shown when more than one), linkedActivities }
function appMenu(s, t) {
    const i18nd = t.i18nd
    const rows = []
    for (const a of s.jumpActions)
        rows.push(action("jumpAction", plain(a.text), a.icon, { arg: a.name }))
    // arg: what the row said when shown - not a toggle of whatever is true
    // when it is chosen (review 2026-12-13, F28-DS).
    rows.push(action("favorite", s.isFavorite ? i18nd(domain, "Remove from Favorites") : i18nd(domain, "Add to Favorites"),
                     s.isFavorite ? "bookmark-remove" : "bookmark-new", { enabled: !s.favoritesLocked, arg: s.isFavorite ? "remove" : "add" }))
    if (s.inFolder)
        rows.push(action("removeFromFolder", i18nd(domain, "Remove from Folder"), "folder-remove"))
    if (s.canSelect) {
        rows.push(action("selection", s.isSelected ? i18nd(domain, "Remove from Selection") : i18nd(domain, "Add to Selection"),
                         s.isSelected ? "edit-select-none" : "edit-select-all"))
        rows.push(separator())
    }
    if (s.canPin)
        rows.push(action("pin", i18nd(domain, "Pin to Task Manager"), "pin"))
    if (s.canAddToDesktop)
        rows.push(action("addToDesktop", i18nd(domain, "Add to Desktop"), "desktop"))
    // Not for a document favourite: kmenuedit got its path (review 2026-12-14
    // second round, F26-GLM).
    if (s.canEdit)
        rows.push(action("edit", i18nd(domain, "Edit Application"), "document-edit"))
    if (s.canDiscover)
        rows.push(action("discover", i18nd(domain, "Manage in Discover…"), "plasmadiscover"))
    if (s.canAddToFolder)
        rows.push(folderTarget(s, t))
    if (s.activities.length > 1)
        rows.push(activityTarget(s, t))
    rows.push(separator())
    rows.push(action("hide", s.isHidden ? i18nd(domain, "Unhide Application") : i18nd(domain, "Hide Application"),
                     s.isHidden ? "view-visible" : "view-hidden"))
    return rows
}

// A multi-selection of @p s.count apps, @p s.favoriteCount of them favourites.
// @p s: { count, favoriteCount, favoritesLocked, canPin, canAddToDesktop,
//         canAddToFolder, folders }
function selectionMenu(s, t) {
    const i18nd = t.i18nd
    const i18ndp = t.i18ndp
    const nonFavorites = s.count - s.favoriteCount
    const rows = []
    if (nonFavorites > 0)
        rows.push(action("addFavorites", i18ndp(domain, "Add %1 to Favorites", "Add %1 to Favorites", nonFavorites), "bookmark-new",
                         { enabled: !s.favoritesLocked }))
    if (s.favoriteCount > 0)
        rows.push(action("removeFavorites", i18ndp(domain, "Remove %1 from Favorites", "Remove %1 from Favorites", s.favoriteCount),
                         "bookmark-remove", { enabled: !s.favoritesLocked }))
    // Pin, Add to Desktop and Copy Paths act on the selected apps that have a
    // .desktop file, so they count those - "Pin 3" pinned 2 when a selected
    // favourite had none (review 2026-12-14, F23-DS).
    const files = s.fileCount === undefined ? s.count : s.fileCount
    if (s.canPin && files > 0)
        rows.push(action("pin", i18ndp(domain, "Pin %1 to Task Manager", "Pin %1 to Task Manager", files), "pin"))
    if (s.canAddToDesktop && files > 0)
        rows.push(action("addToDesktop", i18ndp(domain, "Add %1 to Desktop", "Add %1 to Desktop", files), "desktop"))
    rows.push(action("launch", i18ndp(domain, "Launch %1 application", "Launch %1 applications", s.count), "system-run"))
    if (s.canAddToFolder)
        rows.push(folderTarget({ folders: s.folders, currentFolderId: "" }, t))
    rows.push(separator())
    if (files > 0)
        rows.push(action("copyPaths", i18ndp(domain, "Copy %1 path", "Copy %1 paths", files), "edit-copy"))
    rows.push(action("hide", i18ndp(domain, "Hide %1 application", "Hide %1 applications", s.count), "view-hidden"))
    rows.push(separator())
    rows.push(action("selection", i18nd(domain, "Remove from Selection"), "edit-select-none"))
    return rows
}

// A favourites folder (#18).
// @p s: { memberCount, enableActivities, isGlobal }
function favoritesFolderMenu(s, t) {
    const i18nd = t.i18nd
    const rows = [action("openFolder", i18nd(domain, "Open Folder"), "folder-open"),
                  action("launchAll", i18nd(domain, "Launch All"), "system-run", { enabled: s.memberCount > 0 }),
                  action("renameFolder", i18nd(domain, "Rename Folder…"), "edit-rename")]
    if (s.enableActivities)
        rows.push(action("folderGlobal", i18nd(domain, "Show in all activities"), "", { checkable: true, checked: s.isGlobal }))
    rows.push(separator())
    rows.push(action("ungroupFolder", i18nd(domain, "Ungroup Folder"), "folder-remove"))
    return rows
}

// A folder of the system menu (#201).
// @p s: { appCount, canOpen } - the apps directly in it, which "Launch"
// starts; its tile counts its subfolders' too, so the row says how many it
// launches (review 2026-12-13, A7-DS). canOpen false (a sub-header of the
// category sections, which have no folder to open into) leaves "Open" out.
function menuFolderMenu(s, t) {
    const i18nd = t.i18nd
    const launch = s.appCount > 0 ? t.i18ndp(domain, "Launch %1 App", "Launch %1 Apps", s.appCount) : i18nd(domain, "Launch All")
    const open = s.canOpen === false ? [] : [action("openFolder", i18nd(domain, "Open Folder"), "folder-open")]
    return open.concat([action("launchAll", launch, "system-run", { enabled: s.appCount > 0 }),
                        action("editMenu", i18nd(domain, "Edit in Menu Editor…"), "kmenuedit")])
}

// The empty space of the favourites (#18).
function emptyAreaMenu(t) {
    const i18nd = t.i18nd
    return [action("createFolder", i18nd(domain, "Create Folder…"), "folder-new")]
}

// A KRunner result: favourite it (an app's), and the runner's own actions.
// @p s: { canFavorite, isFavorite, actions: [{ text, icon, index }] }; an
// action's arg is its KRunner index, which runAction() takes.
function runnerMenu(s, t) {
    const i18nd = t.i18nd
    const rows = []
    if (s.canFavorite) {
        rows.push(action("favorite", s.isFavorite ? i18nd(domain, "Remove from Favorites") : i18nd(domain, "Add to Favorites"),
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
    const i18nd = t.i18nd
    return [action("editCategory", i18nd(domain, "Edit \"%1\" in Menu Editor…", plain(s.categoryName)), "kmenuedit"),
            action("editMenu", i18nd(domain, "Open Menu Editor…"), "kmenuedit")]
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
