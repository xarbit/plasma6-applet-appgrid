/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    What the launcher has (General - Features), and what follows from it:
    the one rule, read by the panel (controllers/Features.qml) and by the
    settings pages, which show only what there is. Pure, so tested on its
    own (tst_Features).

    @p s: { enableAllApps, showCategoryBar, showRecentApps,
            favorites (they are there), sections (the category sections),
            usageHistory (it is read) }
*/

.pragma library

// An All applications tab: switched on, and not the category sections,
// which show every app already (owner, 2026-12-20).
function allApps(s) {
    return s.enableAllApps && !s.sections
}

// No All, and a tab picks what the view shows (the flat grid filters, the
// folders root): none picked is the first category. Not the sections:
// none picked is their top.
function categoriesAreTheTabs(s) {
    return !allApps(s) && !s.sections
}

// The bar, set or forced: without All it is the only way to a category.
function categoryBar(s) {
    return s.showCategoryBar || categoriesAreTheTabs(s)
}

// Without the bar, the favourites are a switch in the search field and a
// page beside All: they are there, and no tab of the bar leads to them.
function favoritesSwitch(s) {
    return s.favorites && !categoryBar(s)
}

// A category can be the start tab: with the bar, the way back out of it,
// or in the sections, a scroll away from every other.
function categoryStart(s) {
    return categoryBar(s) || s.sections
}

// Every app in one view: All, or the category sections. The recents
// show above it, as they do above All.
function everyApp(s) {
    return allApps(s) || !!s.sections
}

// The Recently Used row: from the usage history, above every app or on
// the favourites.
function recents(s) {
    return s.showRecentApps && s.usageHistory && (everyApp(s) || s.favorites)
}

// The Most Used sort, from the usage history; without it, alphabetical.
function sortMode(s, stored) {
    return s.usageHistory ? stored : 0
}

// The launcher opens on the favourites: chosen, and they are there.
function startOnFavorites(s, startWithFavorites) {
    return s.favorites && startWithFavorites
}

// It is the Favorites tab's when the launcher starts there, or has
// neither All nor the sections.
function recentsOnFavorites(s, startWithFavorites) {
    return s.favorites && (startOnFavorites(s, startWithFavorites) || !everyApp(s))
}

// The Favorites & Recent settings page has something to show: the
// favourites, or a place for the Recently Used row.
function favoritesPage(s) {
    return s.favorites || recents(Object.assign({}, s, { showRecentApps: true }))
}
