/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Plasmoid-free body of the Favorites & Recent settings page: the
    favourites - their folders, order, labels, activities, web icons - and
    the recently used row. Hosts inject `configuration` (read/write) and place
    this FormLayout inside their own scrollable page. Value bindings depend on
    `revision` so a host can force a re-read after revert / load-defaults.
*/

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

import org.kde.kirigami as Kirigami

import "../js/constants.js" as Const
import "../js/features.js" as FeatureRules

Kirigami.FormLayout {
    id: root

    // -- Injected context --------------------------------------------------
    property var configuration
    required property var ranges
    property int revision: 0

    // The favourites' settings, only while they are there (General -
    // Features); the recents below stay.
    readonly property bool favoritesOn: { void root.revision; return root.configuration.enableFavorites }
    readonly property bool historyOn: { void root.revision; return root.configuration.enableUsageHistory }

    // -- Favorites --

    Item {
        visible: root.favoritesOn
        Kirigami.FormData.isSection: true
        Kirigami.FormData.label: i18ndc("dev.xarbit.appgrid", "@title:group", "Favorites")
    }
    QQC2.CheckBox {
        id: favoriteFoldersEnabled
        visible: root.favoritesOn
        text: i18nd("dev.xarbit.appgrid", "Enable groups in favorites")
        checked: { void root.revision; return root.configuration.favoriteFoldersEnabled }
        onToggled: root.configuration.favoriteFoldersEnabled = checked
    }
    QQC2.CheckBox {
        id: sortFavoritesAlphabetically
        visible: root.favoritesOn
        text: i18nd("dev.xarbit.appgrid", "Sort favorites alphabetically")
        checked: { void root.revision; return root.configuration.sortFavoritesAlphabetically }
        onToggled: root.configuration.sortFavoritesAlphabetically = checked
    }
    QQC2.CheckBox {
        id: hideLabelsOnFavorites
        visible: root.favoritesOn
        text: i18nd("dev.xarbit.appgrid", "Hide app labels on favorites tab")
        // Not tied to the category bar: the favourites are reachable without
        // it, as the start tab (review 2026-12-13, F1-13).
        checked: { void root.revision; return root.configuration.hideLabelsOnFavorites }
        onToggled: root.configuration.hideLabelsOnFavorites = checked
    }
    QQC2.CheckBox {
        id: enableActivities
        objectName: "enableActivities"
        // It scopes the recents too: there while either is (review
        // 2026-12-20, S3).
        visible: root.favoritesOn || root.historyOn
        text: root.favoritesOn ? i18nd("dev.xarbit.appgrid", "Scope favorites and groups per activity")
                               : i18nd("dev.xarbit.appgrid", "Scope recently used apps per activity")
        checked: { void root.revision; return root.configuration.enableActivities }
        onToggled: root.configuration.enableActivities = checked
    }
    SettingNote {
        visible: root.favoritesOn || root.historyOn
        text: root.favoritesOn
            ? i18nd("dev.xarbit.appgrid",
                "Off keeps favorites and groups global. Turning it off later does not delete per-activity data, it just hides it until enabled again.")
            : i18nd("dev.xarbit.appgrid", "Off, the recently used apps are the same in every activity.")
    }
    QQC2.CheckBox {
        id: loadWebIcons
        visible: root.favoritesOn
        text: i18nd("dev.xarbit.appgrid", "Load icons of web link favorites from their websites")
        checked: { void root.revision; return root.configuration.loadWebIcons }
        onToggled: root.configuration.loadWebIcons = checked
    }
    SettingNote {
        visible: root.favoritesOn
        text: i18nd("dev.xarbit.appgrid",
            "Asks each website for its icon and shows it on this computer. Off, web links show the browser icon and no website is contacted.")
    }

    // The recents live on All or on the favourites (Features.recents):
    // with neither, no row and no settings for it. The category sections
    // have no All.
    readonly property bool recentsOn: {
        void root.revision
        // The row's own switch aside: whether it has a place (js/features.js).
        return FeatureRules.recents({ showRecentApps: true, enableAllApps: root.configuration.enableAllApps,
                                      favorites: root.configuration.enableFavorites,
                                      usageHistory: root.configuration.enableUsageHistory,
                                      sections: root.configuration.categoryView === Const.CategoryView.Titles })
    }

    // -- Recently Used --

    Item {
        visible: root.recentsOn
        Kirigami.FormData.isSection: true
        Kirigami.FormData.label: i18ndc("dev.xarbit.appgrid", "@title:group", "Recently Used")
    }
    QQC2.CheckBox {
        id: showRecentApps
        objectName: "showRecentApps"
        visible: root.recentsOn
        text: i18nd("dev.xarbit.appgrid", "Show recently used applications")
        checked: { void root.revision; return root.configuration.showRecentApps }
        onToggled: root.configuration.showRecentApps = checked
    }
    // Where the row goes (js/features.js recentsOnFavorites; review
    // 2026-12-20, UX N7).
    SettingNote {
        objectName: "recentsPlaceNote"
        visible: root.recentsOn && showRecentApps.checked
        text: i18nd("dev.xarbit.appgrid", "The row shows above All applications, or on Favorites when AppGrid opens there or has no All applications tab.")
    }
    // 0 = as many as fit the row; more than fit and the row scrolls (#216).
    QQC2.SpinBox {
        id: recentAppsCount
        visible: root.recentsOn
        Layout.leftMargin: Kirigami.Units.gridUnit
        Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Number of apps:")
        enabled: showRecentApps.checked
        from: root.ranges.recentAppsCount.min; to: root.ranges.recentAppsCount.max
        textFromValue: (value, locale) => value === 0
                       ? i18ndc("dev.xarbit.appgrid", "@item:inrange as many recent apps as fit the row", "As many as fit")
                       : Number(value).toLocaleString(locale, "f", 0)
        valueFromText: (text, locale) => text === i18ndc("dev.xarbit.appgrid", "@item:inrange as many recent apps as fit the row", "As many as fit")
                       ? 0 : Number.fromLocaleString(locale, text)
        value: { void root.revision; return root.configuration.recentAppsCount }
        onValueModified: root.configuration.recentAppsCount = value
    }
    QQC2.CheckBox {
        id: hideFavoritesFromRecents
        objectName: "hideFavoritesFromRecents"
        visible: root.recentsOn && root.favoritesOn
        Layout.leftMargin: Kirigami.Units.gridUnit
        text: i18nd("dev.xarbit.appgrid", "Leave favorites out of recently used")
        enabled: showRecentApps.checked
        checked: { void root.revision; return root.configuration.hideFavoritesFromRecents }
        onToggled: root.configuration.hideFavoritesFromRecents = checked
    }
    SettingNote {
        objectName: "recentsOffHint"
        visible: root.recentsOn && !showRecentApps.checked
        text: i18nd("dev.xarbit.appgrid", "These need the row: turn on Show recently used applications above.")
    }
}
