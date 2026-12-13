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
    required property var directoryLister
    required property var sysInfoProvider
    required property var updateChecker

    signal fileOpened()
    signal directoryNavigated(string path)

    function focusFileList() { fileBrowser.focusList() }
    function activateFileCurrent() { fileBrowser.activateCurrent() }

    // -- Help --
    Prefix.PrefixHelpView {
        anchors.fill: parent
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
        anchors.fill: parent
        active: prefixView.mode === PrefixModes.INFO
        sourceComponent: Prefix.PrefixInfoView {
            showScrollbars: prefixView.showScrollbars
            sysInfoProvider: prefixView.sysInfoProvider
            updateChecker: prefixView.updateChecker
        }
    }

    // -- Hidden apps --
    Prefix.PrefixHiddenView {
        anchors.fill: parent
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
        directoryLister: prefixView.directoryLister
        onFileOpened: prefixView.fileOpened()
        onDirectoryNavigated: function(path) { prefixView.directoryNavigated(path) }
    }
}
