/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    What the launcher has (General - Features), and what follows from it,
    for the panel's views: the one place they learn it. The rule itself is
    js/features.js, which the settings pages read too. Each part is there
    or not, never greyed out:

    - the favourites: whether the controller has them (it makes them only
      while they are on, AppGridController::setFavoritesEnabled);
    - All applications: a tab of its own over the app list. Off, the
      categories are the tabs, so the category bar always shows where a
      tab filters or roots the view. The category sections have no All:
      they show every app already (owner, 2026-12-20), and keep the bar
      optional - everything is a scroll away;
    - the Recently Used row: on All, or on the Favorites tab when the
      launcher starts there or has no All; with neither, nowhere;
    - the usage history: whether the controller reads it (it does only
      while it is on); without it no Recently Used row and no Most Used.

    The app list underneath stays whatever is switched off: the search and
    the categories read it.
*/

import QtQuick

import "../js/features.js" as FeatureRules

QtObject {
    // --- Inputs (set by GridPanel) ---

    // The settings (ConfigCache).
    property var settings: null
    // The controller's favourites model, null without them.
    property var favoritesModel: null
    // A section per category (the categoryView setting).
    property bool categorySections: false
    // The controller's usage history, null without it.
    property var appUsage: null

    // --- What there is ---

    readonly property bool favorites: !!favoritesModel
    readonly property var _state: ({
        enableAllApps: !!settings && settings.enableAllApps,
        showCategoryBar: !!settings && settings.showCategoryBar,
        showRecentApps: !!settings && settings.showRecentApps,
        favorites: favorites,
        sections: categorySections,
        usageHistory: usageHistory
    })
    readonly property bool usageHistory: !!appUsage
    // Commands in the search field (t:).
    readonly property bool searchCommands: !settings || settings.enableSearchCommands
    readonly property bool allApps: FeatureRules.allApps(_state)
    readonly property bool categoriesAreTheTabs: FeatureRules.categoriesAreTheTabs(_state)
    readonly property bool categoryBar: FeatureRules.categoryBar(_state)
    readonly property bool favoritesSwitch: FeatureRules.favoritesSwitch(_state)
    readonly property bool categoryStart: FeatureRules.categoryStart(_state)
    readonly property bool recents: FeatureRules.recents(_state)
    readonly property int sortMode: FeatureRules.sortMode(_state, !!settings && settings.sortMode || 0)
    readonly property bool startOnFavorites: FeatureRules.startOnFavorites(_state, !!settings && settings.startWithFavorites)
    readonly property bool recentsOnFavorites: FeatureRules.recentsOnFavorites(_state, !!settings && settings.startWithFavorites)
}
