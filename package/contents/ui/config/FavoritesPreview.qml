/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The Favorites tab with the recently used row over it, as the Favorites &
    Recent page's settings make them. The apps are samples.
*/

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

import org.kde.kirigami as Kirigami

import "../widgets"

PreviewFrame {
    id: preview

    // { favorites, groups, names, sorted, webIcons, recents, recentsCount
    //   (0: as many as fit), withoutFavorites }
    required property var look

    Accessible.name: i18ndc("dev.xarbit.appgrid", "@info:whatsthis", "Preview of the favorites and the recently used apps")

    readonly property int _columns: 5
    // Names of apps, not to translate. Not in the order of the alphabet.
    readonly property var favoritesShown: {
        const all = [["KMail", "internet-mail"], ["Dolphin", "system-file-manager"], ["kde.org", look.webIcons ? "kde" : "internet-web-browser"], ["Falkon", "falkon"]]
        if (!look.groups)
            all.push(["Ark", "ark"])
        if (look.sorted)
            all.sort((a, b) => a[0].toLowerCase() < b[0].toLowerCase() ? -1 : 1)
        const group = look.groups ? [[i18ndc("dev.xarbit.appgrid", "@label a sample name of a group of favorites", "Work"), ""]] : []
        return group.concat(all)
    }
    readonly property var recentsShown: {
        const all = [["Konsole", "utilities-terminal"], ["Dolphin", "system-file-manager"], ["Gwenview", "gwenview"], ["KMail", "internet-mail"],
                     ["KCalc", "accessories-calculator"], ["Elisa", "elisa"], ["Okular", "okular"], ["Kate", "kate"]]
        const left = look.withoutFavorites ? all.filter(app => app[0] !== "Dolphin" && app[0] !== "KMail") : all
        return left.slice(0, Math.min(_columns, look.recentsCount || _columns))
    }

    component Tile: ColumnLayout {
        id: tile
        required property var modelData // [name, icon]; no icon: a group
        property bool named: true
        Layout.fillWidth: true
        Layout.preferredWidth: 1
        spacing: Kirigami.Units.smallSpacing
        Item {
            Layout.alignment: Qt.AlignHCenter
            implicitWidth: Kirigami.Units.iconSizes.large
            implicitHeight: implicitWidth
            Kirigami.Icon {
                visible: tile.modelData[1] !== ""
                anchors.fill: parent
                source: tile.modelData[1]
                fallback: "internet-web-browser"
            }
            Rectangle {
                visible: tile.modelData[1] === ""
                anchors.fill: parent
                radius: Kirigami.Units.cornerRadius
                color: Qt.alpha(Kirigami.Theme.textColor, 0.1)
                Grid {
                    anchors.centerIn: parent
                    columns: 2
                    spacing: 2
                    Repeater {
                        model: ["kate", "okular", "elisa", "gwenview"]
                        delegate: Kirigami.Icon {
                            required property string modelData
                            width: Kirigami.Units.iconSizes.small
                            height: width
                            source: modelData
                        }
                    }
                }
            }
        }
        QQC2.Label {
            Layout.fillWidth: true
            // Its room stays, as in the launcher.
            opacity: tile.named ? 1 : 0
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
            text: tile.modelData[0]
            textFormat: Text.PlainText
            Accessible.ignored: true
        }
    }
    // Five places, filled or not: the tiles of both rows stand in line.
    component Tiles: RowLayout {
        id: tiles
        required property var apps
        property bool named: true
        Layout.fillWidth: true
        Repeater {
            model: tiles.apps
            delegate: Tile { named: tiles.named }
        }
        Repeater {
            model: preview._columns - tiles.apps.length
            delegate: Item {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
            }
        }
    }

    SectionLabel {
        visible: preview.look.recents
        text: i18nd("dev.xarbit.appgrid", "Recently Used")
        Accessible.ignored: true
    }
    Tiles {
        objectName: "previewRecents"
        visible: preview.look.recents
        apps: preview.recentsShown
    }
    SectionLabel {
        visible: preview.look.favorites
        text: i18nd("dev.xarbit.appgrid", "Favorites")
        Accessible.ignored: true
    }
    Tiles {
        objectName: "previewFavorites"
        visible: preview.look.favorites
        apps: preview.favoritesShown
        named: preview.look.names
    }
}
