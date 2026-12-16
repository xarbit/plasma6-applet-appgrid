/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.components as PlasmaComponents

import "../js/gridnav.js" as GridNav
import "../js/constants.js" as Const

PlasmaComponents.ScrollView {
    id: fileBrowser

    property string path: ""
    property Item searchField: null
    // Lists directories asynchronously: requestDirectoryListing(path), and
    // the answer as signal directoryListed(path, entries) with entries of
    // { name, path, icon, isDir }. The plasmoid bridge, injected.
    required property var directoryLister
    // Typing a path fires a request per keystroke; wait for a pause.
    property int listingDelay: 150

    signal fileOpened()
    signal directoryNavigated(string path)

    function focusList() { fileList.forceActiveFocus() }
    function activateCurrent() { fileList.activateCurrent() }

    PlasmaComponents.ScrollBar.horizontal.policy: PlasmaComponents.ScrollBar.AlwaysOff

    // A path typed while the browser is hidden (another prefix mode) is not
    // listed; it is when the browser shows.
    onVisibleChanged: if (visible) listingDebounce.restart()

    ListView {
        id: fileList
        // Touch flick tuning shared with the app grids (#234).
        maximumFlickVelocity: Const.FLICK_MAX_VELOCITY
        flickDeceleration: Const.FLICK_DECELERATION
        objectName: "fileList"
        clip: true

        // Inside the ListView, not beside it: the ListView must be the
        // ScrollView's only child to become its content; with a sibling the
        // ScrollView wraps it in a Flickable of its own and the list gets
        // no size - the browser shows nothing.
        Timer {
            id: listingDebounce
            interval: fileBrowser.listingDelay
            onTriggered: {
                if (fileBrowser.visible && fileBrowser.directoryLister)
                    fileBrowser.directoryLister.requestDirectoryListing(fileBrowser.path)
            }
        }
        currentIndex: 0
        boundsBehavior: Flickable.StopAtBounds
        highlightMoveDuration: 0

        highlight: Rectangle {
            color: Kirigami.Theme.highlightColor
            radius: Kirigami.Units.cornerRadius
        }

        model: ListModel { id: fileModel }

        function show(items) {
            fileModel.clear()
            for (var i = 0; i < items.length; i++)
                fileModel.append(items[i])
            currentIndex = fileModel.count > 0 ? 0 : -1
        }

        Keys.onReturnPressed: activateCurrent()
        Keys.onEnterPressed: activateCurrent()
        Keys.onPressed: function(event) {
            if (event.key === Qt.Key_Backspace && fileBrowser.searchField) {
                // As in the field: the selection, or the character before
                // the caret - not the last one wherever the caret was
                // (review 2026-12-15, E3-SO).
                const field = fileBrowser.searchField
                field.forceActiveFocus()
                if (field.selectedText.length > 0)
                    field.remove(field.selectionStart, field.selectionEnd)
                else if (field.cursorPosition > 0)
                    field.remove(field.cursorPosition - 1, field.cursorPosition)
                event.accepted = true
            } else if (GridNav.typedText(event.text, event.modifiers).length > 0 && fileBrowser.searchField) {
                fileBrowser.searchField.forceActiveFocus()
                fileBrowser.searchField.insert(fileBrowser.searchField.cursorPosition,
                                               GridNav.typedText(event.text, event.modifiers))
                event.accepted = true
            }
        }

        function activateCurrent() {
            if (currentIndex < 0 || currentIndex >= fileModel.count)
                return
            var item = fileModel.get(currentIndex)
            if (item.isDir) {
                fileBrowser.directoryNavigated(item.path + "/")
            } else {
                // Percent-encode each segment: a "#", "?" or "%" in a name
                // would otherwise truncate or change the path.
                Qt.openUrlExternally("file://" + item.path.split("/").map(encodeURIComponent).join("/"))
                fileBrowser.fileOpened()
            }
        }

        delegate: PlasmaComponents.ItemDelegate {
            id: fileDelegate
            width: fileList.width
            height: Kirigami.Units.iconSizes.medium + Kirigami.Units.smallSpacing * 2
            highlighted: fileList.currentIndex === model.index

            contentItem: RowLayout {
                spacing: Kirigami.Units.largeSpacing

                Kirigami.Icon {
                    implicitWidth: Kirigami.Units.iconSizes.medium
                    implicitHeight: Kirigami.Units.iconSizes.medium
                    source: model.icon || "application-x-generic"
                }

                PlasmaComponents.Label {
                    Layout.fillWidth: true
                    textFormat: Text.PlainText
                    text: model.name || ""
                    elide: Text.ElideRight
                    color: fileDelegate.highlighted
                           ? Kirigami.Theme.highlightedTextColor
                           : Kirigami.Theme.textColor
                }

                // A folder opens: the theme's arrow, which points the other
                // way right to left (go-next-symbolic-rtl) - a ">" did not
                // (review 2026-12-15, F16-SO).
                Kirigami.Icon {
                    visible: model.isDir
                    source: "go-next-symbolic"
                    implicitWidth: Kirigami.Units.iconSizes.small
                    implicitHeight: Kirigami.Units.iconSizes.small
                    opacity: 0.6
                }
            }

            MouseArea {
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onEntered: fileList.currentIndex = model.index
                onClicked: fileList.activateCurrent()
            }
        }

        Connections {
            target: fileBrowser
            function onPathChanged() { listingDebounce.restart() }
        }

        Connections {
            target: fileBrowser.directoryLister
            ignoreUnknownSignals: true
            // Answers for a path the user has typed past are dropped.
            function onDirectoryListed(path, entries) {
                if (path === fileBrowser.path)
                    fileList.show(entries)
            }
        }
    }
}
