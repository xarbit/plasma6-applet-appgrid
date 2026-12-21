/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    A small screen with the launcher on it, where it opens and how: whole,
    or as its search bar alone. A picture: it takes no input and says
    nothing to a screen reader.
*/

pragma ComponentBehavior: Bound

import QtQuick

import org.kde.kirigami as Kirigami

Item {
    id: picture

    // The verticalOffset setting: -100 the top, 0 the middle, 100 the bottom
    // of the free space.
    property int position: 0
    property bool searchBarOnly: false
    property real screenWidth: Kirigami.Units.gridUnit * 9

    implicitWidth: screenWidth
    implicitHeight: screen.height

    Rectangle {
        id: screen
        anchors.horizontalCenter: parent.horizontalCenter
        width: picture.screenWidth
        height: width * 0.6
        radius: Kirigami.Units.cornerRadius
        color: Qt.tint(Kirigami.Theme.backgroundColor, Qt.alpha(Kirigami.Theme.highlightColor, 0.45))
        border.width: 2
        border.color: Qt.alpha(Kirigami.Theme.textColor, 0.6)

        Rectangle {
            id: panel
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 2 }
            height: screen.height * 0.08
            color: Qt.tint(Kirigami.Theme.backgroundColor, Qt.alpha(Kirigami.Theme.textColor, 0.15))
        }
        Rectangle {
            id: launcher
            objectName: "launcherInPicture"
            readonly property real _margin: 4
            readonly property real _whole: screen.height * 0.55
            anchors.horizontalCenter: parent.horizontalCenter
            // The bar opens where the whole launcher's top is, and grows down.
            y: _margin + (panel.y - 2 * _margin - _whole) * (picture.position + 100) / 200
            width: screen.width * 0.38
            height: picture.searchBarOnly ? field.height + 6 : _whole
            radius: 2
            color: Kirigami.Theme.backgroundColor
            border.width: 1
            border.color: Qt.alpha(Kirigami.Theme.textColor, 0.4)
            Rectangle {
                id: field
                x: 3
                y: 3
                width: parent.width - 6
                height: Math.max(3, screen.height * 0.05)
                color: Qt.alpha(Kirigami.Theme.textColor, 0.3)
            }
            Grid {
                visible: !picture.searchBarOnly
                anchors.horizontalCenter: parent.horizontalCenter
                y: field.y + field.height + spacing
                columns: 5
                spacing: launcher.width * 0.06
                Repeater {
                    model: 15
                    delegate: Rectangle {
                        width: launcher.width * 0.11
                        height: width
                        radius: 1
                        color: Kirigami.Theme.highlightColor
                    }
                }
            }
        }
    }
}
