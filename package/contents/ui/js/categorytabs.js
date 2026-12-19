/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The category tabs as the menu tree has them, while the menu is arranged
    in AppGrid (docs/menu-editing.md): an edit shows on the tabs at once,
    before KSycoca has read it and the apps' model follows.
*/

.pragma library

// The group a tab stands for, as the tree names it ("Games/"), or "".
function groupPath(path) {
    return !path ? "" : path.endsWith("/") ? path : path + "/"
}

// The tabs @p keys (the apps' model's order) in the tree's order
// (@p groups: MenuTreeModel's categories, null: as they are). @p pathOf(key)
// a tab's group. A tab of a group the tree no longer has goes; one with no
// group (the root's apps) keeps its place.
function arrange(keys, pathOf, groups) {
    if (!groups)
        return keys
    const order = {}
    groups.forEach((g, i) => order[g.path] = i)
    const path = k => groupPath(pathOf(k))
    const shown = keys.filter(k => path(k) === "" || order[path(k)] !== undefined)
    const placed = shown.filter(k => path(k) !== "").sort((a, b) => order[path(a)] - order[path(b)])
    let next = 0
    return shown.map(k => path(k) === "" ? k : placed[next++])
}

// The tree's group of the tab @p key ({path, name, icon}), or null.
function groupOf(key, pathOf, groups) {
    const at = groupPath(pathOf(key))
    return at && groups ? groups.find(g => g.path === at) || null : null
}
