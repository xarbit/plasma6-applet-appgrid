/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.components as PlasmaComponents
import "../js/constants.js" as Const
import "../js/gridnav.js" as GridNav

PlasmaComponents.ScrollView {
    id: fileBrowser

    property string path: ""
    property PlasmaComponents.TextField searchField: null
    property bool fieldBelow: false
    // The files service (SystemActions), injected: lists directories
    // asynchronously - requestDirectoryListing(path), and the answer as signal
    // directoryListed(path, entries) with entries of { name, path, icon,
    // isDir } - and opens a file with openFile(path), through KIO.
    required property var files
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
    // Built on demand (PrefixModeView's Loader): visible from the start, so
    // no change fires; list the first path here.
    Component.onCompleted: listingDebounce.restart()

    ListView {
        id: fileList
        // Touch flick tuning shared with the app grids (#234).
        maximumFlickVelocity: Const.FLICK_MAX_VELOCITY
        flickDeceleration: Const.FLICK_DECELERATION
        objectName: "fileList"
        // A list for a screen reader, as the grids are (review 2026-12-14, F13-GLM).
        Accessible.role: Accessible.List
        Accessible.name: i18nd("dev.xarbit.appgrid", "Files")
        clip: true

        // Inside the ListView, not beside it: the ListView must be the
        // ScrollView's only child to become its content; with a sibling the
        // ScrollView wraps it in a Flickable of its own and the list gets
        // no size - the browser shows nothing.
        Timer {
            id: listingDebounce
            interval: fileBrowser.listingDelay
            onTriggered: {
                if (fileBrowser.visible && fileBrowser.files)
                    fileBrowser.files.requestDirectoryListing(fileBrowser.path)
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
            for (let i = 0; i < items.length; i++)
                fileModel.append(items[i])
            currentIndex = fileModel.count > 0 ? 0 : -1
        }

        Keys.onReturnPressed: activateCurrent()
        Keys.onEnterPressed: activateCurrent()
        Keys.onUpPressed: GridNav.upOrToField(fileList, fileBrowser.searchField)
        Keys.onDownPressed: GridNav.downOrToField(fileList, fileBrowser.searchField, fileBrowser.fieldBelow)
        // Typing goes back to the field (Shift types too: "F" narrows the
        // list like "f").
        Keys.onPressed: event => event.accepted = GridNav.typeIntoField(event, fileBrowser.searchField)

        function activateCurrent() {
            if (currentIndex < 0 || currentIndex >= fileModel.count)
                return
            var item = fileModel.get(currentIndex)
            if (item.isDir) {
                fileBrowser.directoryNavigated(item.path + "/")
            } else {
                fileBrowser.files.openFile(item.path)
                fileBrowser.fileOpened()
            }
        }

        delegate: PlasmaComponents.ItemDelegate {
            required property var model
            id: fileDelegate
            width: fileList.width
            height: Kirigami.Units.iconSizes.medium + Kirigami.Units.smallSpacing * 2
            highlighted: fileList.currentIndex === fileDelegate.model.index
            // The row's text is in Labels: name it for a screen reader
            // (review 2026-12-13, F1-06).
            Accessible.name: fileDelegate.model.name || ""
            Accessible.description: fileDelegate.model.isDir ? i18nd("dev.xarbit.appgrid", "Folder") : ""
            Accessible.role: Accessible.ListItem

            contentItem: RowLayout {
                spacing: Kirigami.Units.largeSpacing

                Kirigami.Icon {
                    implicitWidth: Kirigami.Units.iconSizes.medium
                    implicitHeight: Kirigami.Units.iconSizes.medium
                    source: fileDelegate.model.icon || "application-x-generic"
                }

                PlasmaComponents.Label {
                    Layout.fillWidth: true
                    textFormat: Text.PlainText
                    text: fileDelegate.model.name || ""
                    elide: Text.ElideRight
                    color: fileDelegate.highlighted
                           ? Kirigami.Theme.highlightedTextColor
                           : Kirigami.Theme.textColor
                }

                // A folder opens: the theme's arrow, which points the other
                // way right to left (go-next-symbolic-rtl) - a ">" did not
                // (review 2026-12-15, F16-SO).
                Kirigami.Icon {
                    visible: fileDelegate.model.isDir
                    source: "go-next-symbolic"
                    implicitWidth: Kirigami.Units.iconSizes.small
                    implicitHeight: Kirigami.Units.iconSizes.small
                    opacity: 0.6
                }
            }

            MouseArea {
                objectName: "rowMouse"
                anchors.fill: parent
                hoverEnabled: true
                onEntered: fileList.currentIndex = fileDelegate.model.index
                // The row clicked or tapped, not the one last hovered: a touch
                // has no hover, and opened whichever row was current (review
                // 2026-12-14, F13-DS).
                onClicked: {
                    fileList.currentIndex = fileDelegate.model.index
                    fileList.activateCurrent()
                }
            }
        }

        Connections {
            target: fileBrowser
            function onPathChanged() { listingDebounce.restart() }
        }

        Connections {
            target: fileBrowser.files
            ignoreUnknownSignals: true
            // Answers for a path the user has typed past are dropped.
            function onDirectoryListed(path, entries) {
                if (path === fileBrowser.path)
                    fileList.show(entries)
            }
        }
    }
}
