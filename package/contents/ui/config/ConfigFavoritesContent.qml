/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Plasmoid-free body of the Favorites & Recent settings page: the
    favourites - their folders, order, names, web icons -, the recently used
    row, and whether each activity has its own, over a preview of them.
    Hosts inject `configuration` (read/write) and give it their page: it
    scrolls itself (PreviewPage). Value bindings depend on `revision` so a
    host can force a re-read after revert / load-defaults.
*/

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

import org.kde.kirigami as Kirigami

import "../js/constants.js" as Const
import "../js/features.js" as FeatureRules

PreviewPage {
    id: root

    // -- Injected context --------------------------------------------------
    property var configuration
    required property var ranges
    property int revision: 0
    // A Panel widget opened the settings: its popup has a width of its own.
    property bool popup: false

    // The favourites' settings, only while they are there (General -
    // Features); the recents below stay.
    readonly property bool favoritesOn: { void root.revision; return root.configuration.enableFavorites }
    readonly property bool historyOn: { void root.revision; return root.configuration.enableUsageHistory }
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

    compactHeight: Kirigami.Units.gridUnit * 7
    preview: FavoritesPreview {
        objectName: "favoritesPreview"
        anchors.fill: parent
        look: {
            void root.revision
            const c = root.configuration
            return { favorites: root.favoritesOn, groups: c.favoriteFoldersEnabled, names: !c.hideLabelsOnFavorites, sorted: c.sortFavoritesAlphabetically,
                     webIcons: c.loadWebIcons, recents: root.recentsOn && c.showRecentApps, recentsCount: c.recentAppsCount,
                     withoutFavorites: root.favoritesOn && c.hideFavoritesFromRecents, titles: c.showSectionTitles,
                     iconSize: c.iconSize, independentTextSize: c.independentTextSize, reduceGridSpacing: c.reduceGridSpacing,
                     columns: root.popup ? Const.POPUP_COLUMNS : c.gridColumns }
        }
    }

    // One column for all of it, in the middle of the page.
    component Group: ColumnLayout {
        Layout.alignment: Qt.AlignHCenter
        Layout.preferredWidth: Kirigami.Units.gridUnit * 25
        Layout.maximumWidth: Kirigami.Units.gridUnit * 25
        spacing: Kirigami.Units.largeSpacing
    }

    // -- Favorites --

    SectionTitle {
        visible: root.favoritesOn
        text: i18ndc("dev.xarbit.appgrid", "@title:group", "Favorites")
        iconName: "bookmarks-symbolic"
    }
    Group {
        visible: root.favoritesOn
        QQC2.CheckBox {
            id: favoriteFoldersEnabled
            text: i18nd("dev.xarbit.appgrid", "Groups")
            checked: { void root.revision; return root.configuration.favoriteFoldersEnabled }
            onToggled: root.configuration.favoriteFoldersEnabled = checked
        }
        // Said the positive way round: the setting hides them.
        QQC2.CheckBox {
            id: favoriteNames
            objectName: "favoriteNames"
            text: i18nd("dev.xarbit.appgrid", "App names under the icons")
            checked: { void root.revision; return !root.configuration.hideLabelsOnFavorites }
            onToggled: root.configuration.hideLabelsOnFavorites = !checked
        }
        QQC2.CheckBox {
            id: sortFavoritesAlphabetically
            text: i18nd("dev.xarbit.appgrid", "Sort alphabetically")
            checked: { void root.revision; return root.configuration.sortFavoritesAlphabetically }
            onToggled: root.configuration.sortFavoritesAlphabetically = checked
        }
        ColumnLayout {
            spacing: 0
            QQC2.CheckBox {
                id: loadWebIcons
                text: i18nd("dev.xarbit.appgrid", "Fetch the icons of web links from their websites")
                checked: { void root.revision; return root.configuration.loadWebIcons }
                onToggled: root.configuration.loadWebIcons = checked
                Accessible.description: webIconsNote.text
            }
            SettingNote {
                id: webIconsNote
                Layout.leftMargin: loadWebIcons.indicator.width + loadWebIcons.spacing
                text: i18nd("dev.xarbit.appgrid", "Off, they show the browser's icon and no website is contacted.")
            }
        }
    }

    // -- Recently Used --

    SectionTitle {
        visible: root.recentsOn
        text: i18ndc("dev.xarbit.appgrid", "@title:group", "Recently Used")
        iconName: "document-open-recent-symbolic"
    }
    Group {
        visible: root.recentsOn
        ColumnLayout {
            spacing: 0
            QQC2.CheckBox {
                id: showRecentApps
                objectName: "showRecentApps"
                visible: root.recentsOn
                text: i18nd("dev.xarbit.appgrid", "Show recently used apps")
                checked: { void root.revision; return root.configuration.showRecentApps }
                onToggled: root.configuration.showRecentApps = checked
            }
            // Where the row goes (js/features.js recentsOnFavorites; review
            // 2026-12-20, UX N7).
            SettingNote {
                objectName: "recentsPlaceNote"
                Layout.leftMargin: showRecentApps.indicator.width + showRecentApps.spacing
                visible: root.recentsOn && showRecentApps.checked
                text: i18nd("dev.xarbit.appgrid", "Above All applications, or on Favorites when AppGrid opens there or has no All applications tab.")
            }
        }
        // 0 = as many as fit the row; more than fit and the row scrolls (#216).
        RowLayout {
            id: howMany
            // The number to go back to; five until there was one.
            property int number: 5
            Layout.leftMargin: showRecentApps.indicator.width + showRecentApps.spacing
            enabled: showRecentApps.checked
            spacing: Kirigami.Units.largeSpacing
            QQC2.CheckBox {
                id: recentsFit
                objectName: "recentsFit"
                text: i18ndc("dev.xarbit.appgrid", "@option:check how many recently used apps the row shows", "As many as fit")
                checked: { void root.revision; return root.configuration.recentAppsCount === 0 }
                onToggled: {
                    if (checked)
                        howMany.number = recentAppsCount.value
                    root.configuration.recentAppsCount = checked ? 0 : howMany.number
                }
            }
            QQC2.SpinBox {
                id: recentAppsCount
                objectName: "recentAppsCount"
                enabled: !recentsFit.checked
                from: Math.max(1, root.ranges.recentAppsCount.min); to: root.ranges.recentAppsCount.max
                value: { void root.revision; return root.configuration.recentAppsCount || howMany.number }
                onValueModified: root.configuration.recentAppsCount = value
                Accessible.name: i18nd("dev.xarbit.appgrid", "Number of recently used apps")
            }
            QQC2.Label {
                enabled: !recentsFit.checked
                text: i18ndcp("dev.xarbit.appgrid", "@label after a number of apps", "app", "apps", recentAppsCount.value)
            }
        }
        QQC2.CheckBox {
            id: hideFavoritesFromRecents
            objectName: "hideFavoritesFromRecents"
            visible: root.recentsOn && root.favoritesOn
            Layout.leftMargin: showRecentApps.indicator.width + showRecentApps.spacing
            text: i18nd("dev.xarbit.appgrid", "Leave out favorites")
            enabled: showRecentApps.checked
            checked: { void root.revision; return root.configuration.hideFavoritesFromRecents }
            onToggled: root.configuration.hideFavoritesFromRecents = checked
        }
        SettingNote {
            objectName: "recentsOffHint"
            visible: root.recentsOn && !showRecentApps.checked
            text: i18nd("dev.xarbit.appgrid", "These need the row: turn on Show recently used apps above.")
        }
    }

    // -- Activities --

    // The recents are scoped too: there while either is (review 2026-12-20,
    // S3).
    SectionTitle {
        visible: root.favoritesOn || root.historyOn
        text: i18ndc("dev.xarbit.appgrid", "@title:group", "Activities")
        iconName: "activities-symbolic"
    }
    Group {
        objectName: "enableActivities"
        visible: root.favoritesOn || root.historyOn
        readonly property bool own: { void root.revision; return root.configuration.enableActivities }
        id: activities
        Accessible.role: Accessible.Grouping
        Accessible.name: i18ndc("dev.xarbit.appgrid", "@title:group", "Activities")
        RadioChoice {
            objectName: "activitiesSame"
            text: root.favoritesOn ? i18nd("dev.xarbit.appgrid", "The same favorites and recently used apps in every activity")
                                   : i18nd("dev.xarbit.appgrid", "The same recently used apps in every activity")
            chosen: !activities.own
            onPicked: root.configuration.enableActivities = false
        }
        ColumnLayout {
            spacing: 0
            RadioChoice {
                id: ownActivities
                objectName: "activitiesOwn"
                text: i18nd("dev.xarbit.appgrid", "Each activity has its own")
                chosen: activities.own
                onPicked: root.configuration.enableActivities = true
            }
            SettingNote {
                visible: root.favoritesOn
                Layout.leftMargin: ownActivities.indicator.width + ownActivities.spacing
                text: i18nd("dev.xarbit.appgrid", "Changing back deletes nothing: what each activity had is only not shown.")
            }
        }
    }
}
