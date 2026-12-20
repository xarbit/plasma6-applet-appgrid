/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The category tabs' edits while the menu's categories are arranged in
    AppGrid (docs/menu-editing.md, #241): a tab moved along the bar, an app
    or a category tile dropped on one, and the tabs as the menu tree has
    them at once. Pure rules over the injected models; the bar and the
    tab's menu (PanelMenus) both go through them.

    A tab stands for a top-level group of the menu: its key's menu path
    ("Games/"). One with none (the root's apps) is no group to edit.
*/

import QtQuick

import "../js/categorytabs.js" as CategoryTabs

QtObject {
    id: root

    // The apps' model (a tab's menu path) and the menu tree (the edits).
    property var appsModel: null
    property var menuTree: null
    // The grid shows the menu's groups: the group an app is dragged from
    // is the one shown.
    property bool menuGroupsShown: false
    // Where the flat grid's apps are, in the menu: the selected tab's
    // category ("" for All), null where the grid is no list of the menu's
    // apps (the favourites). Bound by the host.
    property var flatScope: null

    // The menu is arranged here: the tabs move and take drops.
    readonly property bool editable: !!menuTree && menuTree.editable
    // The tree's categories for the bar while editable (null else).
    readonly property var categories: editable ? menuTree.categories : null

    // The group of the tab of @p key ("Games/"), or "".
    function groupOf(key) {
        return key && appsModel ? CategoryTabs.groupPath(appsModel.categoryMenuPath(key)) : ""
    }

    // The tab of @p key placed before the one of @p before ("" last).
    function moveTab(key, before) {
        const path = groupOf(key)
        const beside = before ? groupOf(before) : ""
        if (!editable || path === "" || key === before || (before && beside === ""))
            return false
        return menuTree.placeGroup(path, beside)
    }

    // Its neighbours in the bar's order @p tabs, by their groups ("" none).
    function neighbours(key, tabs) {
        const at = (tabs || []).indexOf(key)
        return { left: at > 0 ? groupOf(tabs[at - 1]) : "",
                 right: at >= 0 && at + 1 < tabs.length ? groupOf(tabs[at + 1]) : "" }
    }

    // Move Left / Move Right (@p step -1 / 1) along the bar's order @p tabs:
    // before its left neighbour, or its right one before it.
    // ponytail: left is the one before in the bar's order; a right-to-left
    // bar shows it on the right - swap the step there if asked.
    function moveAlong(key, tabs, step) {
        const at = (tabs || []).indexOf(key)
        const other = at >= 0 ? tabs[at + step] : undefined
        if (other === undefined)
            return false
        return step < 0 ? moveTab(key, other) : moveTab(other, key)
    }

    // Where the menu's edits of the apps @p sids start, shown under
    // @p scope (a section's or sub-section's menu path; undefined: the flat
    // grid's): { edits, from, scope } - from the category they are all in,
    // or null: in several there, or not all in one (then they are added,
    // or moved out of all of them outright); scope, where it looked (null:
    // the group open). The menu's groups shown: the group open, as they are
    // in it. Nowhere of the menu's (null scope): no edits.
    function originOf(sids, scope) {
        if (!editable)
            return { edits: false, from: null, scope: null }
        if (menuGroupsShown) {
            const inIt = sids.every(sid => menuTree.placesOf(sid).indexOf(menuTree.currentPath) >= 0)
            return { edits: inIt, from: inIt ? menuTree.currentPath : null, scope: null }
        }
        const under = scope === undefined ? flatScope : scope
        if (under === null || under === undefined)
            return { edits: false, from: null, scope: null }
        let from = undefined
        for (const sid of sids) {
            const places = menuTree.placesOf(sid).filter(p => p.indexOf(under) === 0)
            if (places.length !== 1 || (from !== undefined && from !== places[0]))
                return { edits: true, from: null, scope: under }
            from = places[0]
        }
        return { edits: true, from: from, scope: under }
    }

    // What an app or a category tile dropped on the tab of @p key does:
    // "move", "add" or "" (not taken).
    //   * an app, from the category it is in where it was dragged
    //     (originOf; @p scope as there): moved - or added, with @p copy
    //     (Ctrl), or where it is in several there (out of which?); not
    //     where it is already. Moving it out of all of them is its menu's,
    //     said outright ("Move from Both Categories to").
    //   * a category tile, while the grid shows the menu's groups: moved,
    //     not into itself, one inside it or where it is already.
    // @p sids the apps dragged, @p folderId a category tile dragged (or "").
    function dropAction(key, sids, folderId, scope, copy) {
        const path = groupOf(key)
        if (!editable || path === "")
            return ""
        if (folderId)
            return menuGroupsShown && path.indexOf(folderId) !== 0 && folderId.replace(/[^/]+\/$/, "") !== path ? "move" : ""
        const apps = sids || []
        const origin = apps.length > 0 ? originOf(apps, scope) : { edits: false, from: null }
        if (!origin.edits || !menuTree.acceptsApps(path))
            return ""
        if (copy || origin.from === null)
            return apps.every(sid => menuTree.placesOf(sid).indexOf(path) >= 0) ? "" : "add"
        return origin.from !== path ? "move" : ""
    }
    function drop(key, sids, folderId, scope, copy) {
        const action = dropAction(key, sids, folderId, scope, copy)
        const path = groupOf(key)
        if (action === "move" && folderId)
            return menuTree.moveGroup(folderId, path) !== ""
        if (action === "move")
            return menuTree.moveApps(sids, originOf(sids, scope).from, path)
        if (action === "add")
            return menuTree.copyApps(sids, path)
        return false
    }

    // An app dragged along the category sections and let go
    // (CategoryRowsModel.dragResult: where it was, where it is, the order
    // there), made in the menu: within its group, that order; into another
    // group, moved there from the one it is in - added with @p copy (Ctrl)
    // or where it is in several there - and put in its place. One shown
    // in a sub-section but in a group folded into it is in no order shown:
    // moved, not reordered there. False when nothing is made: the sections
    // then put it back.
    function sectionDrop(result, copy) {
        if (!editable || !result || !result.moved)
            return false
        const groupPath = (folder, category) => folder ? CategoryTabs.groupPath(folder) : groupOf(category)
        const shownIn = groupPath(result.fromFolder, result.fromCategory)
        const to = groupPath(result.toFolder, result.toCategory)
        if (shownIn === "" || to === "")
            return false
        const sids = [result.storageId]
        const from = originOf(sids, shownIn).from
        if (to === shownIn)
            return from === to && menuTree.placeApps(to, result.order)
        if (!menuTree.acceptsApps(to))
            return false
        const placed = copy || from === null ? menuTree.copyApps(sids, to) : menuTree.moveApps(sids, from, to)
        if (placed)
            menuTree.placeApps(to, result.order)
        return placed
    }
}
