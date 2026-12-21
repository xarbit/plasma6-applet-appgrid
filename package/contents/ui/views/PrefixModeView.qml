/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Switcher for prefix mode views: help, terminal.
    Each mode is implemented in its own component under prefix/.
*/

pragma ComponentBehavior: Bound

import QtQuick
import org.kde.plasma.components as PlasmaComponents

import "../prefix" as Prefix
import "../js/prefixmodes.js" as PrefixModes

Item {
    id: prefixView

    property string mode: ""
    property string argument: ""
    property PlasmaComponents.TextField searchField: null
    // It stands below the page: Down past the end goes back to it, too.
    property bool fieldBelow: false
    required property bool showScrollbars

    // Down (or Enter) from the search field into the shown mode's content:
    // the help page (review 2026-12-13, F1-05). False when the mode has none.
    function focusContent() {
        switch (prefixView.mode) {
        case PrefixModes.HELP: (helpLoader.item as Prefix.PrefixHelpView)?.forceActiveFocus(); return true
        }
        return false
    }

    // Each page is built only while its prefix is on (review 2026-12-14, F17-DS).

    // -- Help --
    Loader {
        id: helpLoader
        anchors.fill: parent
        active: prefixView.mode === PrefixModes.HELP
        sourceComponent: Prefix.PrefixHelpView {
            returnFocusTo: prefixView.searchField
            fieldBelow: prefixView.fieldBelow
            showScrollbars: prefixView.showScrollbars
        }
    }

    // -- Terminal --
    Loader {
        anchors.fill: parent
        active: prefixView.mode === PrefixModes.TERMINAL
        sourceComponent: Prefix.PrefixCommandView {
            argument: prefixView.argument
        }
    }
}
