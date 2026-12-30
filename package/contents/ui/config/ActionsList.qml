/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The launcher's actions in one list, the built-in ones and the user's own:
    the order they show in, each on or off (as Plasma's System Tray settings
    have it), moved by the handle (ReorderGrip). A line under the last one
    with a button: what follows goes into the menu. Emits edited(rows) with headeractions.js' rows.
*/

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

import org.kde.kirigami as Kirigami

import "../js/customheaderactions.js" as CustomHeaderActions
import "../js/headeractions.js" as HeaderActions
import "../js/richtext.js" as RichText

ListFrame {
    id: root

    // headeractions.js state().rows.
    property var rows: []
    // header-action id -> available now (#194); one that is false is greyed.
    property var availability: ({})
    // The last action with a button; "" when all have one, or none does.
    property string lastWithButton: ""
    // The actions stand in a bar of their own: each can stand apart from
    // the others (headeractions.js byPosition).
    property bool positions: false
    signal edited(var rows)
    // Where one stands: with the others ("—", where the bar's alignment
    // puts them), or apart at the left edge, in the middle, at the right
    // edge - the bar's own alignment words.
    readonly property var _places: [
        { value: "", text: "—" },
        { value: HeaderActions.POSITION_LEFT, text: i18ndc("dev.xarbit.appgrid", "@option:radio where the buttons stand", "Left") },
        { value: HeaderActions.POSITION_CENTER, text: i18ndc("dev.xarbit.appgrid", "@option:radio where the buttons stand", "Center") },
        { value: HeaderActions.POSITION_RIGHT, text: i18ndc("dev.xarbit.appgrid", "@option:radio where the buttons stand", "Right") }
    ]

    readonly property var labels: ({
        "updateCheck": i18nd("dev.xarbit.appgrid", "Update"),
        "sleep": i18nd("dev.xarbit.appgrid", "Sleep"),
        "hibernate": i18nd("dev.xarbit.appgrid", "Hibernate"),
        "restart": i18nd("dev.xarbit.appgrid", "Restart"),
        "shutdown": i18nd("dev.xarbit.appgrid", "Shut Down"),
        "lock": i18nd("dev.xarbit.appgrid", "Lock"),
        "logout": i18nd("dev.xarbit.appgrid", "Log Out"),
        "switchuser": i18nd("dev.xarbit.appgrid", "Switch User"),
        "settings": i18nd("dev.xarbit.appgrid", "Settings"),
        "pin": i18ndc("dev.xarbit.appgrid", "@action:button keep the launcher open", "Keep Open")
    })

    // The rows by id; the order shown is the list's.
    property var _byId: ({})
    // Later, once: an edit writes several settings, and in between the rows
    // read half of it.
    onRowsChanged: Qt.callLater(_sync)
    Component.onCompleted: _sync()
    function _sync() {
        const byId = {}
        rows.forEach(row => byId[row.id] = row)
        _byId = byId
        list.order.sync(rows.map(row => row.id))
    }
    function _rows() { return list.order.keys().map(id => _byId[id]) }
    function _change(id, values) {
        root.edited(_rows().map(row => row.id === id ? Object.assign({}, row, values) : row))
    }
    function _remove(id) { root.edited(_rows().filter(row => row.id !== id)) }
    function _add() {
        const record = CustomHeaderActions.blank(_rows().filter(row => row.custom).map(row => row.id))
        dialog.edit(record, true, done => root.edited(_rows().concat([{ id: done.id, on: true, custom: done }])))
    }

    ActionDialog {
        id: dialog
        objectName: "actionDialog"
    }

    Kirigami.InlineViewHeader {
        Layout.fillWidth: true
        // The page names it.
        text: ""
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

    ReorderList {
        id: list
        objectName: "actionsList"
        Accessible.name: i18ndc("dev.xarbit.appgrid", "@title:group", "Actions")

        delegate: Item {
            id: slot
            required property int index
            required property string key
            readonly property string actionId: key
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

                    ReorderGrip {
                        objectName: "grip_" + slot.actionId
                        order: list.order
                        key: slot.actionId
                        row: slot.index
                        label: slot.label
                        listItem: item
                        listView: list
                        onMoved: root.edited(root._rows())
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
                    QQC2.ComboBox {
                        objectName: "position_" + slot.actionId
                        visible: root.positions
                        enabled: slot.row.on && slot.available
                        model: root._places
                        textRole: "text"
                        valueRole: "value"
                        currentIndex: Math.max(0, root._places.findIndex(place => place.value === (slot.row.position ?? "")))
                        Accessible.name: i18nd("dev.xarbit.appgrid", "Alignment")
                        Accessible.description: slot.label
                        onActivated: root._change(slot.actionId, { position: currentValue })
                    }
                    QQC2.ToolButton {
                        objectName: "edit_" + slot.actionId
                        visible: !!slot.row.custom
                        icon.name: "document-edit"
                        display: QQC2.AbstractButton.IconOnly
                        readonly property string label: i18ndc("dev.xarbit.appgrid", "@action:button %1 is a header action's name", "Edit %1", slot.label)
                        // The user's own words are never markup.
                        text: RichText.neutralize(label)
                        Accessible.name: label
                        QQC2.ToolTip.text: RichText.plainAsRich(label)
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
                        readonly property string label: i18ndc("dev.xarbit.appgrid", "@action:button %1 is a header action's name", "Remove %1", slot.label)
                        // The user's own words are never markup.
                        text: RichText.neutralize(label)
                        Accessible.name: label
                        QQC2.ToolTip.text: RichText.plainAsRich(label)
                        QQC2.ToolTip.visible: hovered
                        QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
                        onClicked: root._remove(slot.actionId)
                    }
                }
            }
            // From here on in the menu.
            Rectangle {
                objectName: "line_" + slot.actionId
                visible: root.lastWithButton !== "" && root.lastWithButton === slot.actionId
                anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
                height: 2
                z: 1
                color: Kirigami.Theme.highlightColor
            }
        }
    }
}
