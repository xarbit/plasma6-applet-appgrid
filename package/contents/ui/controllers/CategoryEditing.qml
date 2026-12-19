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

    // An app or a category tile dropped on the tab of @p key: what Move to
    // Category / a category's Move to would do. Only while the grid shows
    // the menu's groups; not into the category it is in, nor a category
    // into itself, one inside it or where it is already.
    // @p sids the apps dragged, @p folderId a category tile dragged (or "").
    function canDrop(key, sids, folderId) {
        const path = groupOf(key)
        if (!menuGroupsShown || !editable || path === "")
            return false
        if (folderId)
            return path.indexOf(folderId) !== 0 && folderId.replace(/[^/]+\/$/, "") !== path
        return (sids || []).length > 0 && menuTree.acceptsApps(path) && menuTree.currentPath !== path
    }
    function drop(key, sids, folderId) {
        if (!canDrop(key, sids, folderId))
            return false
        const path = groupOf(key)
        return folderId ? menuTree.moveGroup(folderId, path) !== ""
                        : menuTree.moveApps(sids, menuTree.currentPath, path)
    }
}
