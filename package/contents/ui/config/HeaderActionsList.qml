/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The header's actions in one list, the built-in ones and the user's own:
    the order they show in, each on or off (as Plasma's System Tray settings
    have it). Dragged by the handle, or moved with Up and Down while it has
    the focus. A line under the last one in the header: what follows goes
    into the menu. Emits edited(rows) with headeractions.js' rows.
*/

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

import org.kde.kirigami as Kirigami

import "../js/customheaderactions.js" as CustomHeaderActions
import "../js/headeractions.js" as HeaderActions

Rectangle {
    id: root

    // headeractions.js state().rows.
    property var rows: []
    // header-action id -> available now (#194); one that is false is greyed.
    property var availability: ({})
    // The last action in the header; "" when all fit, or none does.
    property string lastInHeader: ""
    signal edited(var rows)

    readonly property var labels: ({
        "updateCheck": i18nd("dev.xarbit.appgrid", "Update"),
        "sleep": i18nd("dev.xarbit.appgrid", "Sleep"),
        "hibernate": i18nd("dev.xarbit.appgrid", "Hibernate"),
        "restart": i18nd("dev.xarbit.appgrid", "Restart"),
        "shutdown": i18nd("dev.xarbit.appgrid", "Shut Down"),
        "lock": i18nd("dev.xarbit.appgrid", "Lock"),
        "logout": i18nd("dev.xarbit.appgrid", "Log Out"),
        "switchuser": i18nd("dev.xarbit.appgrid", "Switch User"),
        "settings": i18nd("dev.xarbit.appgrid", "Settings")
    })

    Kirigami.Theme.colorSet: Kirigami.Theme.View
    Kirigami.Theme.inherit: false
    color: Kirigami.Theme.backgroundColor
    radius: Kirigami.Units.cornerRadius
    border.width: 1
    border.color: Qt.alpha(Kirigami.Theme.textColor, 0.25)
    implicitHeight: column.implicitHeight + 2 * column.anchors.margins

    // The order shown, by id; the rows themselves by id beside it. A model
    // of its own, so that a row that moves is the same row after: it keeps
    // the drag and the focus.
    ListModel { id: order }
    property var _byId: ({})
    // Later, once: an edit writes several settings, and in between the rows
    // read half of it.
    onRowsChanged: Qt.callLater(_sync)
    Component.onCompleted: _sync()
    function _sync() {
        const byId = {}
        rows.forEach(row => byId[row.id] = row)
        _byId = byId
        if (rows.length === order.count && rows.every((row, i) => row.id === order.get(i).actionId))
            return
        order.clear()
        rows.forEach(row => order.append({ actionId: row.id }))
    }
    function _rows() {
        const out = []
        for (let i = 0; i < order.count; ++i)
            out.push(_byId[order.get(i).actionId])
        return out
    }
    function _change(id, values) {
        root.edited(_rows().map(row => row.id === id ? Object.assign({}, row, values) : row))
    }
    function _remove(id) { root.edited(_rows().filter(row => row.id !== id)) }
    // By id: the model's order, which the view follows a moment later.
    function _moveBy(id, step) {
        const from = _rows().findIndex(row => row.id === id)
        const to = from + step
        if (from < 0 || to < 0 || to >= order.count)
            return
        order.move(from, to, 1)
        root.edited(_rows())
    }
    function _add() {
        const record = CustomHeaderActions.blank(_rows().filter(row => row.custom).map(row => row.id))
        dialog.edit(record, true, done => root.edited(_rows().concat([{ id: done.id, on: true, custom: done }])))
    }

    HeaderActionDialog {
        id: dialog
        objectName: "actionDialog"
    }

    ColumnLayout {
        id: column
        anchors.fill: parent
        anchors.margins: 1
        spacing: 0

        Kirigami.InlineViewHeader {
            Layout.fillWidth: true
            text: i18ndc("dev.xarbit.appgrid", "@title:group", "Actions")
            actions: [
                Kirigami.Action {
                    objectName: "resetOrder"
                    text: i18ndc("dev.xarbit.appgrid", "@action:button the header actions' default order", "Reset Order")
                    icon.name: "edit-reset"
                    enabled: JSON.stringify(HeaderActions.defaultOrder(root.rows).map(row => row.id)) !== JSON.stringify(root.rows.map(row => row.id))
                    onTriggered: root.edited(HeaderActions.defaultOrder(root._rows()))
                },
                Kirigami.Action {
                    objectName: "addAction"
                    text: i18ndc("dev.xarbit.appgrid", "@action:button a header action of the user's own", "Add…")
                    icon.name: "list-add"
                    onTriggered: root._add()
                }
            ]
        }

        // All of it shown: the page scrolls.
        ListView {
            id: list
            objectName: "actionsList"
            Layout.fillWidth: true
            Layout.preferredHeight: contentHeight
            interactive: false
            // Up and Down are the handle's; no current row, which would take
            // the focus from it as the rows move.
            keyNavigationEnabled: false
            currentIndex: -1
            model: order
            Accessible.role: Accessible.List
            Accessible.name: i18ndc("dev.xarbit.appgrid", "@title:group", "Actions")
            moveDisplaced: Transition {
                YAnimator {
                    duration: Kirigami.Units.longDuration
                    easing.type: Easing.InOutQuad
                }
            }

            delegate: Item {
                id: slot
                required property int index
                required property string actionId
                readonly property var row: root._byId[actionId] ?? { id: actionId, on: false, custom: null }
                readonly property bool available: !!row.custom || root.availability[actionId] !== false
                readonly property string label: row.custom ? CustomHeaderActions.displayLabel(row.custom) : (root.labels[actionId] ?? actionId)

                width: ListView.view.width
                implicitHeight: item.implicitHeight

                // The handle moves this, not the delegate.
                QQC2.ItemDelegate {
                    id: item
                    width: slot.width
                    down: false
                    focusPolicy: Qt.NoFocus
                    highlighted: false

                    contentItem: RowLayout {
                        spacing: Kirigami.Units.largeSpacing

                        FocusScope {
                            id: grip
                            objectName: "grip_" + slot.actionId
                            implicitWidth: handle.implicitWidth
                            implicitHeight: handle.implicitHeight
                            activeFocusOnTab: true
                            Accessible.role: Accessible.Button
                            Accessible.name: i18ndc("dev.xarbit.appgrid", "@action:button %1 is a header action's name", "Reorder %1", slot.label)
                            Accessible.description: i18ndc("dev.xarbit.appgrid", "@info:whatsthis", "Up and Down move it.")
                            Keys.onUpPressed: root._moveBy(slot.actionId, -1)
                            Keys.onDownPressed: root._moveBy(slot.actionId, 1)
                            Rectangle {
                                anchors.fill: parent
                                anchors.margins: -Kirigami.Units.smallSpacing / 2
                                visible: grip.activeFocus
                                radius: Kirigami.Units.cornerRadius
                                color: "transparent"
                                border.width: 1
                                border.color: Kirigami.Theme.focusColor
                            }
                            Kirigami.ListItemDragHandle {
                                id: handle
                                readonly property int index: slot.index
                                listItem: item
                                listView: list
                                onMoveRequested: (oldIndex, newIndex) => order.move(oldIndex, newIndex, 1)
                                // Stored once it is let go, not at each row passed.
                                onDropped: root.edited(root._rows())
                            }
                        }
                        QQC2.CheckBox {
                            objectName: "on_" + slot.actionId
                            enabled: slot.available
                            checked: slot.row.on && slot.available
                            Accessible.name: i18ndc("dev.xarbit.appgrid", "@option:check %1 is a header action's name", "Show %1", slot.label)
                            onToggled: root._change(slot.actionId, { on: checked })
                        }
                        Kirigami.Icon {
                            implicitWidth: Kirigami.Units.iconSizes.smallMedium
                            implicitHeight: implicitWidth
                            source: slot.row.custom ? slot.row.custom.icon : HeaderActions.iconFor(slot.actionId)
                            enabled: slot.row.on && slot.available
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 0
                            QQC2.Label {
                                Layout.fillWidth: true
                                text: slot.label
                                textFormat: Text.PlainText
                                elide: Text.ElideRight
                                enabled: slot.row.on && slot.available
                            }
                            SettingNote {
                                objectName: "note_" + slot.actionId
                                Layout.maximumWidth: -1
                                Layout.preferredWidth: 0
                                visible: text.length > 0
                                wrapMode: slot.row.custom ? Text.NoWrap : Text.WordWrap
                                elide: slot.row.custom ? Text.ElideRight : Text.ElideNone
                                text: slot.row.custom
                                    ? (slot.row.custom.runInTerminal
                                        ? i18ndc("dev.xarbit.appgrid", "@info %1 is a command", "%1 · in a terminal", slot.row.custom.command)
                                        : slot.row.custom.command)
                                    : slot.actionId === "updateCheck"
                                        ? i18nd("dev.xarbit.appgrid", "Shows when there is an update, beside the other buttons.")
                                        : slot.available ? "" : i18nd("dev.xarbit.appgrid", "Not available on this system")
                            }
                        }
                        QQC2.ToolButton {
                            objectName: "edit_" + slot.actionId
                            visible: !!slot.row.custom
                            icon.name: "document-edit"
                            display: QQC2.AbstractButton.IconOnly
                            text: i18ndc("dev.xarbit.appgrid", "@action:button %1 is a header action's name", "Edit %1", slot.label)
                            QQC2.ToolTip.text: text
                            QQC2.ToolTip.visible: hovered
                            QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
                            onClicked: {
                                // The row may be gone by OK (Defaults).
                                const id = slot.actionId
                                dialog.edit(slot.row.custom, false, done => root._change(id, { custom: done }))
                            }
                        }
                        QQC2.ToolButton {
                            objectName: "remove_" + slot.actionId
                            visible: !!slot.row.custom
                            icon.name: "edit-delete"
                            display: QQC2.AbstractButton.IconOnly
                            text: i18ndc("dev.xarbit.appgrid", "@action:button %1 is a header action's name", "Remove %1", slot.label)
                            QQC2.ToolTip.text: text
                            QQC2.ToolTip.visible: hovered
                            QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
                            onClicked: root._remove(slot.actionId)
                        }
                    }
                }
                // From here on in the menu.
                Rectangle {
                    objectName: "line_" + slot.actionId
                    visible: root.lastInHeader !== "" && root.lastInHeader === slot.actionId
                    anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
                    height: 2
                    z: 1
                    color: Kirigami.Theme.highlightColor
                }
            }
        }
    }
}
