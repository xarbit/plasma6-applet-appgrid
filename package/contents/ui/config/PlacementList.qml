/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Where the launcher's bars stand (#221), as a list: what is above the line
    stands above the apps, what is below it below them. Each bar is moved by
    its handle (ReorderGrip); the search field takes the actions with it while
    they stand beside it. The rule is js/barplacement.js. Only shows and asks:
    the page stores.
*/

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

import org.kde.kirigami as Kirigami

import "../js/barplacement.js" as Placement

ListFrame {
    id: root

    // The settings barPlacement, actionsBesideSearch, actionsBeforeSearch
    // and showActions.
    required property var placement
    required property bool actionsBeside
    property bool actionsBefore: false
    required property bool actionsShown
    // The category bar is there; forced, it is no choice (Features).
    required property bool categoriesShown
    property bool categoriesForced: false

    signal placed(var placement)
    // Beside the field, and there before it; or in a bar of their own.
    signal actionsPlaceRequested(bool beside, bool before)
    signal actionsShownRequested(bool shown)
    signal categoriesShownRequested(bool shown)

    readonly property var _parts: Placement.parts({ stored: placement, actionsBeside: actionsBeside })
    on_PartsChanged: list.order.sync(_parts)
    Component.onCompleted: list.order.sync(_parts)

    readonly property var _labels: ({
        "search": i18ndc("dev.xarbit.appgrid", "@label a part of the launcher", "Search field"),
        "categories": i18ndc("dev.xarbit.appgrid", "@label a part of the launcher", "Category bar"),
        "actions": i18ndc("dev.xarbit.appgrid", "@label a part of the launcher", "Actions")
    })
    readonly property var _icons: ({ "search": "search-symbolic", "categories": "view-list-icons-symbolic", "actions": "system-shutdown-symbolic" })

    // What a bar is called.
    component Name: RowLayout {
        id: name
        required property string part
        property bool shown: true
        spacing: Kirigami.Units.largeSpacing
        Kirigami.Icon {
            implicitWidth: Kirigami.Units.iconSizes.smallMedium
            implicitHeight: implicitWidth
            source: root._icons[name.part] ?? ""
            enabled: name.shown
        }
        QQC2.Label {
            Layout.fillWidth: true
            text: root._labels[name.part] ?? ""
            elide: Text.ElideRight
            enabled: name.shown
        }
    }
    // The choice of the actions' place moves the row it is in: the box made
    // there takes the focus over from the one that goes.
    property bool _placeHadFocus: false
    function _placeActions(index) { root.actionsPlaceRequested(index !== _places.bar, index === _places.before) }
    // The boxes' entries, by the side they stand on: before the field is on
    // the right in a language read from the right.
    readonly property var _places: ({ before: 0, after: 1, bar: 2 })
    readonly property bool _rightToLeft: Application.layoutDirection === Qt.RightToLeft
    readonly property string _left: i18ndc("dev.xarbit.appgrid", "@item:inlistbox where the actions stand", "Left of the search field")
    readonly property string _right: i18ndc("dev.xarbit.appgrid", "@item:inlistbox where the actions stand", "Right of the search field")

    // The actions' own choices, in whichever row they stand.
    component ActionsChoices: RowLayout {
        spacing: Kirigami.Units.largeSpacing
        QQC2.ComboBox {
            id: place
            objectName: "actionsPlace"
            enabled: root.actionsShown
            model: [root._rightToLeft ? root._right : root._left,
                    root._rightToLeft ? root._left : root._right,
                    i18ndc("dev.xarbit.appgrid", "@item:inlistbox where the actions stand", "Own bar")]
            currentIndex: !root.actionsBeside ? root._places.bar : root.actionsBefore ? root._places.before : root._places.after
            // Later: this box goes with it.
            onActivated: index => {
                root._placeHadFocus = place.activeFocus
                Qt.callLater(root._placeActions, index)
            }
            Component.onCompleted: {
                if (root._placeHadFocus)
                    place.forceActiveFocus(Qt.OtherFocusReason)
                root._placeHadFocus = false
            }
            Accessible.name: i18nd("dev.xarbit.appgrid", "Where the actions stand")
        }
        QQC2.Switch {
            objectName: "showActions"
            checked: root.actionsShown
            onToggled: root.actionsShownRequested(checked)
            Accessible.name: i18nd("dev.xarbit.appgrid", "Show the actions")
        }
    }

    ReorderList {
        id: list
        objectName: "placementList"
        Accessible.name: i18ndc("dev.xarbit.appgrid", "@title:group", "Placement")

        delegate: Item {
            id: slot
            required property int index
            required property string key
            readonly property bool isLine: key === "apps"

            width: ListView.view.width
            implicitHeight: isLine ? Kirigami.Units.gridUnit : bar.implicitHeight

            // The apps: a line. Room around it, so that a bar can be dragged
            // past it at either end of the list.
            Rectangle {
                objectName: slot.isLine ? "placementLine" : ""
                visible: slot.isLine
                anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter }
                height: 2
                color: Kirigami.Theme.highlightColor
                Accessible.role: Accessible.StaticText
                Accessible.name: i18ndc("dev.xarbit.appgrid", "@info in the list of bars, the place of the app grid", "The apps")
            }

            // The handle moves this, not the delegate.
            QQC2.ItemDelegate {
                id: bar
                visible: !slot.isLine
                width: slot.width
                down: false
                focusPolicy: Qt.NoFocus
                highlighted: false

                contentItem: ColumnLayout {
                    spacing: Kirigami.Units.smallSpacing
                    RowLayout {
                        spacing: Kirigami.Units.largeSpacing
                        ReorderGrip {
                            id: grip
                            objectName: "grip_" + slot.key
                            order: list.order
                            key: slot.key
                            row: slot.index
                            label: root._labels[slot.key] ?? ""
                            listItem: bar
                            listView: list
                            onMoved: root.placed(Placement.moved(root.placement, list.order.keys()))
                        }
                        Name {
                            Layout.fillWidth: true
                            Layout.minimumHeight: Kirigami.Units.gridUnit * 1.8
                            part: slot.key
                            shown: slot.key === "categories" ? root.categoriesShown : slot.key === "actions" ? root.actionsShown : true
                        }
                        QQC2.Switch {
                            objectName: slot.key === "categories" ? "showCategoryBar" : ""
                            visible: slot.key === "categories"
                            enabled: !root.categoriesForced
                            checked: root.categoriesShown
                            onToggled: root.categoriesShownRequested(checked)
                            Accessible.name: i18nd("dev.xarbit.appgrid", "Show the category bar")
                        }
                        Loader {
                            active: slot.key === "actions"
                            visible: active
                            sourceComponent: ActionsChoices {}
                        }
                    }
                    // Beside the search field they are in its row.
                    Loader {
                        Layout.fillWidth: true
                        Layout.leftMargin: grip.width + 2 * Kirigami.Units.largeSpacing
                        active: slot.key === "search" && root.actionsBeside
                        visible: active
                        sourceComponent: RowLayout {
                            spacing: Kirigami.Units.largeSpacing
                            Name {
                                Layout.fillWidth: true
                                part: "actions"
                                shown: root.actionsShown
                            }
                            ActionsChoices {}
                        }
                    }
                }
            }
        }
    }
}
