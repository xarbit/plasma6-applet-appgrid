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
import dev.xarbit.appgrid.models

import "../js/constants.js" as Const
import "../js/recentsrow.js" as RecentsRow

Kirigami.FormLayout {
    id: root

    // -- Injected context --------------------------------------------------
    property var configuration
    required property var ranges
    property int revision: 0

    // -- Favorites --

    Item {
        Kirigami.FormData.isSection: true
        Kirigami.FormData.label: i18ndc("dev.xarbit.appgrid", "@title:group", "Favorites")
    }
    QQC2.CheckBox {
        id: favoriteFoldersEnabled
        text: i18nd("dev.xarbit.appgrid", "Group favorites into folders")
        checked: { void root.revision; return root.configuration.favoriteFoldersEnabled }
        onToggled: root.configuration.favoriteFoldersEnabled = checked
    }
    QQC2.CheckBox {
        id: sortFavoritesAlphabetically
        text: i18nd("dev.xarbit.appgrid", "Sort favorites alphabetically")
        checked: { void root.revision; return root.configuration.sortFavoritesAlphabetically }
        onToggled: root.configuration.sortFavoritesAlphabetically = checked
    }
    QQC2.CheckBox {
        id: hideLabelsOnFavorites
        text: i18nd("dev.xarbit.appgrid", "Hide app labels on favorites tab")
        // Not tied to the category bar: the favourites are reachable without
        // it, as the start tab (review 2026-12-13, F1-13).
        checked: { void root.revision; return root.configuration.hideLabelsOnFavorites }
        onToggled: root.configuration.hideLabelsOnFavorites = checked
    }
    QQC2.CheckBox {
        id: enableActivities
        text: i18nd("dev.xarbit.appgrid", "Scope favorites and folders per activity")
        checked: { void root.revision; return root.configuration.enableActivities }
        onToggled: root.configuration.enableActivities = checked
    }
    QQC2.Label {
        Layout.fillWidth: true
        Layout.maximumWidth: Kirigami.Units.gridUnit * 22
        wrapMode: Text.WordWrap
        font: Kirigami.Theme.smallFont
        opacity: 0.7
        text: i18nd("dev.xarbit.appgrid",
            "Off keeps favorites and folders global. Turning it off later does not delete per-activity data, it just hides it until enabled again.")
    }
    QQC2.CheckBox {
        id: loadWebIcons
        text: i18nd("dev.xarbit.appgrid", "Load icons of web link favorites from their websites")
        checked: { void root.revision; return root.configuration.loadWebIcons }
        onToggled: root.configuration.loadWebIcons = checked
    }
    QQC2.Label {
        Layout.fillWidth: true
        Layout.maximumWidth: Kirigami.Units.gridUnit * 22
        wrapMode: Text.WordWrap
        font: Kirigami.Theme.smallFont
        opacity: 0.7
        text: i18nd("dev.xarbit.appgrid",
            "Asks each website for its icon and shows it on this computer. Off, web links show the browser icon and no website is contacted.")
    }

    // -- Recently Used --

    Item {
        Kirigami.FormData.isSection: true
        Kirigami.FormData.label: i18ndc("dev.xarbit.appgrid", "@title:group", "Recently Used")
    }
    QQC2.CheckBox {
        id: showRecentApps
        objectName: "showRecentApps"
        text: i18nd("dev.xarbit.appgrid", "Show recently used applications")
        // Where the row can show at all (RecentsRow.possible): the sort is
        // the flat grid's, so it does not grey this out for the category
        // views (review 2026-12-15, F11-SO). Read from the settings, which
        // the Layout and General pages set.
        enabled: {
            void root.revision
            return RecentsRow.possible({
                flat: root.configuration.categoryView === Const.CategoryView.Flat,
                folders: root.configuration.categoryView === Const.CategoryView.Folders,
                mostUsed: root.configuration.sortMode === AppFilterModel.MostUsed,
                startWithFavorites: root.configuration.startTab === 1
            })
        }
        checked: { void root.revision; return root.configuration.showRecentApps }
        onToggled: root.configuration.showRecentApps = checked
    }
    // Why it is greyed out, and where to change that: on other pages.
    DisabledHint {
        objectName: "recentsUnavailable"
        visible: !showRecentApps.enabled
        text: root.configuration.categoryView === Const.CategoryView.Folders
            ? i18nd("dev.xarbit.appgrid", "Not with a folder per category: change Show as under Layout → Categories. Or open the launcher on the Favorites tab (General → Opening), where the row shows.")
            : i18nd("dev.xarbit.appgrid", "Not with Most Used in one grid, which has the apps you use most at its top already: change Sort order under Layout → Categories. Or open the launcher on the Favorites tab (General → Opening), where the row shows.")
    }
    // 0 = as many as fit the row; more than fit and the row scrolls (#216).
    QQC2.SpinBox {
        id: recentAppsCount
        Layout.leftMargin: Kirigami.Units.gridUnit
        Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Number of apps:")
        enabled: showRecentApps.checked && showRecentApps.enabled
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
        Layout.leftMargin: Kirigami.Units.gridUnit
        text: i18nd("dev.xarbit.appgrid", "Leave favorites out of recently used")
        enabled: showRecentApps.checked && showRecentApps.enabled
        checked: { void root.revision; return root.configuration.hideFavoritesFromRecents }
        onToggled: root.configuration.hideFavoritesFromRecents = checked
    }
    DisabledHint {
        objectName: "recentsOffHint"
        visible: showRecentApps.enabled && !showRecentApps.checked
        text: i18nd("dev.xarbit.appgrid", "These need the row: turn on Show recently used applications above.")
    }
}
