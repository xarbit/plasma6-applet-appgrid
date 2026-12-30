/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The launcher's search bar in a preview, as the settings make it: the
    search field, and the actions where they stand beside it. Nothing in it
    can be pressed.
*/

import QtQuick
import QtQuick.Layouts

import org.kde.kirigami as Kirigami

import "../controllers"
import "../js/constants.js" as Const
import "../js/features.js" as FeatureRules
import "../js/scale.js" as Scale

RowLayout {
    id: searchBar

    required property var configuration
    required property int revision
    // The launcher's own width, not this item's: they are the same but for
    // the moment of laying out.
    required property real rowWidth
    // The session actions that can run (SessionControl.availability).
    required property var availability
    // The actions stand in it.
    property bool actionsShown: true
    property alias strip: strip
    // Without the category bar, the favourites' switch in the field: the
    // launcher's rule (js/features.js).
    readonly property bool _favoritesSwitch: {
        void revision
        const c = configuration
        return FeatureRules.favoritesSwitch({ favorites: c.enableFavorites, enableAllApps: c.enableAllApps, showCategoryBar: c.showCategoryBar,
                                              sections: c.categoryView === Const.CategoryView.Titles })
    }

    readonly property real _textScale: { void revision; return Scale.textScale(configuration.iconSize, configuration.independentTextSize) }

    spacing: Kirigami.Units.largeSpacing
    // The actions before the field, as the launcher has them (#244).
    LayoutMirroring.enabled: (Application.layoutDirection === Qt.RightToLeft) !== (actionsShown && _before)
    LayoutMirroring.childrenInherit: true
    readonly property bool _before: { void revision; return configuration.actionsBeforeSearch }

    SearchPlaceholder {
        id: placeholderRule
        own: { void searchBar.revision; return searchBar.configuration.searchPlaceholder }
        commands: { void searchBar.revision; return searchBar.configuration.enableSearchCommands }
    }
    PreviewSearchField {
        LayoutMirroring.enabled: Application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true
        Layout.fillWidth: true
        textScale: searchBar._textScale
        text: placeholderRule.text
        favoritesSwitch: searchBar._favoritesSwitch
        // The launcher starts on the favourites (Features.startOnFavorites).
        switchToAll: { void searchBar.revision; return searchBar.configuration.startTab === 1 }
    }
    PreviewStrip {
        id: strip
        visible: searchBar.actionsShown
        configuration: searchBar.configuration
        revision: searchBar.revision
        rowWidth: searchBar.rowWidth
        spacingBeside: searchBar.spacing
        availability: searchBar.availability
    }
}
