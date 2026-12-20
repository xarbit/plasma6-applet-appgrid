/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Shows a list of menu entries (js/menuentries.js) as a native Plasma menu
    (#209): a PlasmaExtras.Menu, a QMenu underneath - the menu Kickoff and the
    rest of Plasma use, with its look, blur, shadow, keyboard and placement.
    It holds no rows of its own: it builds the entries it is opened with, and
    a chosen one comes back as triggered(id, arg) for the owner to act on.

    popup(entries, key) opens it at anchorPoint of anchorItem (where the
    pointer last was, kept by the owner); openBelow(entries, item, key) under
    an item, a button. The same key opened again right as the menu closed -
    the click that dismissed it reaching what opened it - leaves it closed:
    a second click on a button or a row toggles its menu.
*/

pragma ComponentBehavior: Bound

import QtQuick
import org.kde.plasma.extras as PlasmaExtras

Item {
    id: root

    // Where popup() opens: a point of an item.
    property Item anchorItem: null
    property point anchorPoint: Qt.point(0, 0)

    // The entries shown.
    property var entries: []

    // An entry was chosen: its id and, for one of a list, which (arg).
    signal triggered(string id, var arg)

    readonly property bool opened: menu.status === PlasmaExtras.Menu.Open

    visible: false

    function popup(entryList, key) {
        if (!_open(entryList, anchorItem, key))
            return
        menu.placement = PlasmaExtras.Menu.FloatingPopup
        menu.open(Math.round(anchorPoint.x), Math.round(anchorPoint.y))
    }

    function openBelow(entryList, item, key) {
        if (!_open(entryList, item, key))
            return
        menu.placement = Application.layoutDirection === Qt.RightToLeft
                         ? PlasmaExtras.Menu.BottomPosedLeftAlignedPopup
                         : PlasmaExtras.Menu.BottomPosedRightAlignedPopup
        menu.openRelative()
    }

    function close() {
        menu.close()
    }

    // The key the menu was opened for, and the one it just closed for.
    property string _key: ""
    property string _closedKey: ""

    function _open(entryList, item, key) {
        if (key && key === _closedKey && reopenGuard.running) {
            reopenGuard.stop()
            return false
        }
        if (!item || entryList.length === 0)
            return false
        _key = key || ""
        entries = entryList
        menu.visualParent = item
        return true
    }

    // While a just-closed menu ignores a reopen on the same key (the tests
    // wait on this, not on the clock).
    readonly property bool reopenGuarded: reopenGuard.running

    Timer {
        id: reopenGuard
        interval: 250
    }

    PlasmaExtras.Menu {
        id: menu
        onStatusChanged: {
            if (status === PlasmaExtras.Menu.Closed) {
                root._closedKey = root._key
                reopenGuard.restart()
            }
        }
    }

    // The rows, rebuilt from the entries (a menu is a handful of rows).
    Instantiator {
        objectName: "rows"
        model: root.entries
        delegate: entryComponent
        onObjectAdded: (index, object) => menu.addMenuItem(object as PlasmaExtras.MenuItem)
        onObjectRemoved: (index, object) => menu.removeMenuItem(object as PlasmaExtras.MenuItem)
    }

    Component {
        id: subMenuComponent
        PlasmaExtras.Menu {}
    }

    Component {
        id: entryComponent
        PlasmaExtras.MenuItem {
            id: row
            required property var modelData
            readonly property bool isSubmenu: !!modelData.subActions
            // A submenu is a menu of its own, hung on this row's action.
            readonly property PlasmaExtras.Menu subMenu: isSubmenu
                ? subMenuComponent.createObject(row, { visualParent: row.action }) as PlasmaExtras.Menu
                : null

            text: modelData.text ?? ""
            icon: modelData.icon ?? ""
            separator: modelData.type === "separator"
            // A heading: a separator with its text, as QMenu::addSection.
            section: modelData.type === "section"
            enabled: modelData.enabled ?? true
            checkable: modelData.checkable ?? false
            checked: modelData.checked ?? false

            readonly property Instantiator subRows: Instantiator {
                active: row.isSubmenu
                model: row.modelData.subActions
                delegate: entryComponent
                onObjectAdded: (index, object) => row.subMenu.addMenuItem(object as PlasmaExtras.MenuItem)
                onObjectRemoved: (index, object) => row.subMenu.removeMenuItem(object as PlasmaExtras.MenuItem)
            }

            onClicked: if (!isSubmenu && !separator && !section) root.triggered(modelData.id, modelData.arg)
        }
    }
}
