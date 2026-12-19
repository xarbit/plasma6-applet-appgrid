/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    One category tab of the category bar (the delegate over its categories):
    selects the category, asks for the category's menu on a right-click, and
    arms open-on-hover.
*/

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

import org.kde.kirigami as Kirigami
import org.kde.plasma.components as PlasmaComponents

import "../js/richtext.js" as RichText

PlasmaComponents.ToolButton {
    id: root

    // The CategoryBar this tab belongs to.
    required property var bar
    signal contextMenuRequested(string name)

    focusPolicy: Qt.NoFocus
    Layout.fillWidth: true
    Layout.fillHeight: true
    // Icon-only: never squish below the icon + padding; past
    // that the row overflows and scrolls.
    Layout.minimumWidth: root.bar.tabsIconOnly ? root.bar.tabMinWidth : 0
    required property int index
    // The category's key.
    required property string modelData
    readonly property string label: root.bar.tabLabel(root.modelData)
    Kirigami.MnemonicData.enabled: false
    leftPadding: root.bar.tabHPadding
    rightPadding: root.bar.tabHPadding
    text: ""
    contentItem: CategoryTabContent {
        bar: root.bar
        tabId: root.modelData
        label: root.label
        iconSource: root.bar.appsModel
            ? root.bar.appsModel.categoryIcon(root.modelData) : ""
    }
    checked: dropArea.takesDrop
             || (!root.bar.hover.wheelScrolling
                 && !root.bar.favoritesActive
                 && root.bar.currentTab === modelData)
    onClicked: {
        root.bar.selectCategory(modelData)
        root.bar.scrollToSelected()
    }
    onHoveredChanged: hovered ? root.bar.hover.enter(modelData)
                              : root.bar.hover.leave(modelData)

    // Icon-only hides the label, so surface the category name
    // on hover; redundant when the label is already shown.
    PlasmaComponents.ToolTip.text: RichText.plainAsRich(root.label)
    PlasmaComponents.ToolTip.visible: hovered && root.bar.tabsIconOnly
    PlasmaComponents.ToolTip.delay: Kirigami.Units.toolTipDelay

    // The category's menu (its menu folder, for the menu editor): a right
    // click, or a finger's long press - a finger has no right button, and
    // the tiles open theirs the same way (review 2026-12-15, F29-SO).
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.RightButton
        onClicked: root.contextMenuRequested(root.modelData)
    }
    TapHandler {
        acceptedDevices: PointerDevice.TouchScreen
        onLongPressed: root.contextMenuRequested(root.modelData)
    }

    // An app or a category tile dropped here goes into the category
    // (docs/menu-editing.md): the tab shows it will take it, and does not
    // open on the hover - the grid stays where the drag began.
    DropArea {
        id: dropArea
        objectName: "tabDropArea"
        anchors.fill: parent
        enabled: !!root.bar.canDropOnCategory
        property bool takesDrop: false
        function _args(drag) {
            const source = drag.source
            return source ? [source.draggedStorageIds || [], source.sourceFolderId || ""] : [[], ""]
        }
        onEntered: drag => {
            const [sids, folderId] = _args(drag)
            takesDrop = root.bar.canDropOnCategory(root.modelData, sids, folderId)
            drag.accepted = takesDrop
        }
        onExited: takesDrop = false
        onDropped: drop => {
            const [sids, folderId] = _args(drop)
            takesDrop = false
            drop.accepted = root.bar.dropOnCategory(root.modelData, sids, folderId)
        }
    }

    Accessible.name: root.label
    Accessible.role: Accessible.Button
}
