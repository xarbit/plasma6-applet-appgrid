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

import "../controllers"
import "../widgets"

PreviewFrame {
    id: preview

    // { favorites, groups, names, sorted, webIcons, recents, recentsCount
    //   (0: as many as fit), withoutFavorites, titles; iconSize,
    //   independentTextSize, reduceGridSpacing, columns }
    required property var look

    Accessible.name: i18ndc("dev.xarbit.appgrid", "@info:whatsthis", "Preview of the favorites and the recently used apps")

    // As large as in the launcher, by its own sizes.
    GridSizes {
        id: sizes
        preset: preview.look.iconSize
        independentTextSize: preview.look.independentTextSize
        reduceGridSpacing: preview.look.reduceGridSpacing
        columns: preview.look.columns
    }
    frameWidth: sizes.rowWidth + 2 * Kirigami.Units.largeSpacing

    readonly property int _columns: look.columns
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
                     ["KCalc", "accessories-calculator"], ["Elisa", "elisa"], ["Okular", "okular"], ["Kate", "kate"],
                     ["Spectacle", "spectacle"], ["Ark", "ark"], ["Kdenlive", "kdenlive"], ["KClock", "clock"]]
        const left = look.withoutFavorites ? all.filter(app => app[0] !== "Dolphin" && app[0] !== "KMail") : all
        return left.slice(0, Math.min(_columns, look.recentsCount || _columns))
    }

    component Tile: ColumnLayout {
        id: tile
        required property var modelData // [name, icon]; no icon: a group
        property bool named: true
        width: sizes.cellWidth
        spacing: Kirigami.Units.smallSpacing
        Item {
            Layout.alignment: Qt.AlignHCenter
            implicitWidth: sizes.icon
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
                            width: sizes.icon * 0.35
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
            font.pointSize: Kirigami.Theme.defaultFont.pointSize * sizes.textScale
            textFormat: Text.PlainText
            Accessible.ignored: true
        }
    }
    // As many beside each other as in the launcher, the rest below.
    component Tiles: Grid {
        id: tiles
        required property var apps
        property bool named: true
        columns: preview._columns
        rowSpacing: Kirigami.Units.largeSpacing
        Repeater {
            model: tiles.apps
            delegate: Tile { named: tiles.named }
        }
    }

    SectionLabel {
        visible: preview.look.recents && preview.look.titles
        text: i18nd("dev.xarbit.appgrid", "Recently Used")
        Accessible.ignored: true
    }
    Tiles {
        objectName: "previewRecents"
        visible: preview.look.recents
        apps: preview.recentsShown
    }
    SectionLabel {
        // Under the recents only, as the launcher has it: it parts the two.
        visible: preview.look.favorites && preview.look.recents && preview.look.titles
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
