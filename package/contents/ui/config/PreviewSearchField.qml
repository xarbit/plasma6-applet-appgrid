/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The launcher's search field in a preview: as there, its icon and its
    text, no frame. Nothing to type in.
*/

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

import org.kde.kirigami as Kirigami

import "../controllers"

RowLayout {
    id: preview

    property string text: placeholderRule.text
    property real textScale: 1
    // The favourites' switch at the field's end, as the launcher has it
    // without the category bar (SearchBar.favoritesSwitch).
    property bool favoritesSwitch: false
    // Where the launcher starts on the favourites: the way to All.
    property bool switchToAll: false

    // Without settings to follow (the small pictures): the short one.
    SearchPlaceholder { id: placeholderRule; commands: false }

    spacing: Kirigami.Units.smallSpacing

    Kirigami.Icon {
        implicitWidth: Kirigami.Units.iconSizes.smallMedium + Kirigami.Units.smallSpacing
        implicitHeight: implicitWidth
        source: "search-symbolic"
        opacity: 0.5
    }
    QQC2.Label {
        objectName: "previewField"
        Layout.fillWidth: true
        // As high as the launcher's field.
        topPadding: Kirigami.Units.smallSpacing
        bottomPadding: Kirigami.Units.smallSpacing
        text: preview.text
        Accessible.ignored: true
        textFormat: Text.PlainText
        elide: Text.ElideRight
        opacity: 0.6
        font.pointSize: Kirigami.Theme.defaultFont.pointSize * 1.3 * preview.textScale
    }
    Kirigami.Icon {
        objectName: "previewFavoritesSwitch"
        visible: preview.favoritesSwitch
        implicitWidth: Kirigami.Units.iconSizes.smallMedium
        implicitHeight: implicitWidth
        source: preview.switchToAll ? "applications-all-symbolic" : "bookmarks-symbolic"
    }
}
