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
    required property bool showScrollbars

    // Per-mode dependencies, forwarded to the individual prefix views.
    // The controller's LaunchStateStore, for the hidden apps (h:).
    required property var launchState
    // Lists directories for the file browser (f:): SystemActions.
    required property var files
    required property var sysInfoProvider
    required property var updateChecker

    signal fileOpened()
    signal directoryNavigated(string path)

    function focusFileList() { fileBrowser.focusList() }
    function activateFileCurrent() { fileBrowser.activateCurrent() }
    // Down (or Enter) from the search field into the shown mode's content:
    // the file list, the hidden-apps list, the info page's copy button, the
    // help page (review 2026-12-13, F1-05). False when the mode has none.
    function focusContent() {
        switch (prefixView.mode) {
        case PrefixModes.FILES: fileBrowser.focusList(); return true
        case PrefixModes.HIDDEN: hiddenView.focusList(); return true
        case PrefixModes.INFO: if (infoLoader.item) infoLoader.item.focusFirst(); return true
        case PrefixModes.HELP: helpView.forceActiveFocus(); return true
        }
        return false
    }

    // -- Help --
    Prefix.PrefixHelpView {
        id: helpView
        anchors.fill: parent
        returnFocusTo: prefixView.searchField
        visible: prefixView.mode === PrefixModes.HELP
        showScrollbars: prefixView.showScrollbars
    }

    // -- Terminal / Command --
    Prefix.PrefixCommandView {
        mode: prefixView.mode
        argument: prefixView.argument
        visible: prefixView.mode === PrefixModes.TERMINAL || prefixView.mode === PrefixModes.COMMAND
    }

    // -- System info --
    // Built only for i:, as PrefixInfoView expects: it reads /proc and
    // os-release once when built, which must stay off the other prefixes and
    // the launcher's open path (#200).
    Loader {
        id: infoLoader
        anchors.fill: parent
        active: prefixView.mode === PrefixModes.INFO
        sourceComponent: Prefix.PrefixInfoView {
            returnFocusTo: prefixView.searchField
            showScrollbars: prefixView.showScrollbars
            sysInfoProvider: prefixView.sysInfoProvider
            updateChecker: prefixView.updateChecker
        }
    }

    // -- Hidden apps --
    Prefix.PrefixHiddenView {
        id: hiddenView
        anchors.fill: parent
        searchField: prefixView.searchField
        visible: prefixView.mode === PrefixModes.HIDDEN
        launchState: prefixView.launchState
    }

    // -- File browser --
    Prefix.PrefixFileBrowser {
        id: fileBrowser
        anchors.fill: parent
        visible: prefixView.mode === PrefixModes.FILES
        path: prefixView.argument
        searchField: prefixView.searchField
        files: prefixView.files
        onFileOpened: prefixView.fileOpened()
        onDirectoryNavigated: function(path) { prefixView.directoryNavigated(path) }
    }
}
