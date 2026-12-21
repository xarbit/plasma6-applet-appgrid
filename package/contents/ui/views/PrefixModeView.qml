/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Switcher for prefix mode views: help, terminal, command, files, info, hidden.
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

    // Per-mode dependencies, forwarded to the individual prefix views.
    // Lists directories for the file browser (f:): SystemActions.
    required property var files

    signal fileOpened()
    signal directoryNavigated(string path)

    // Enter in "/" opens the current file. Through the Loader: the browser
    // is built only for its prefix (f19b6b0 left this on a removed id, and
    // Enter opened nothing).
    function activateFileCurrent() {
        const browser = fileLoader.item as Prefix.PrefixFileBrowser
        if (browser)
            browser.activateCurrent()
    }
    // Down (or Enter) from the search field into the shown mode's content:
    // the file list, the help page (review 2026-12-13, F1-05). False when the mode has none.
    function focusContent() {
        switch (prefixView.mode) {
        case PrefixModes.FILES: (fileLoader.item as Prefix.PrefixFileBrowser)?.focusList(); return true
        case PrefixModes.HELP: (helpLoader.item as Prefix.PrefixHelpView)?.forceActiveFocus(); return true
        }
        return false
    }

    // Each page is built only while its prefix is on: all five were built on
    // every prefix entry, four of them hidden (review 2026-12-14, F17-DS).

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

    // -- Terminal / Command --
    Loader {
        anchors.fill: parent
        active: prefixView.mode === PrefixModes.TERMINAL || prefixView.mode === PrefixModes.COMMAND
        sourceComponent: Prefix.PrefixCommandView {
            mode: prefixView.mode
            argument: prefixView.argument
        }
    }

    // -- File browser --
    Loader {
        id: fileLoader
        anchors.fill: parent
        active: prefixView.mode === PrefixModes.FILES
        sourceComponent: Prefix.PrefixFileBrowser {
            path: prefixView.argument
            searchField: prefixView.searchField
            fieldBelow: prefixView.fieldBelow
            files: prefixView.files
            onFileOpened: prefixView.fileOpened()
            onDirectoryNavigated: function(path) { prefixView.directoryNavigated(path) }
        }
    }
}
