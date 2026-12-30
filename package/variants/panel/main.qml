/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Root plasmoid item: panel icon + native Plasma popup.
    Opens near the panel icon, like Kickoff.
*/

// Its two Components (the compact and the full representation) live only in
// this file's context and reach `appgrid` from it.
pragma ComponentBehavior: Bound

import QtQuick
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.plasmoid

import "controllers"
import "widgets"
import "views" as Views

// This file talks to the applet's own C++ type (AppGridPlugin: controller,
// launcherConfig, ...) and its config map, whose keys exist only
// at run time: qmllint sees Plasma::Applet and an empty map, so it cannot
// check members here. The rest of the package is checked.
// qmllint disable missing-property

PlasmoidItem {
    id: appgrid

    compactRepresentation: compactRepresentationComponent
    fullRepresentation: fullRepresentationComponent
    preferredRepresentation: compactRepresentation

    activationTogglesExpanded: true

    // "Edit Applications…" in the icon's right-click menu, as Kickoff has it;
    // not on a system-locked desktop.
    Plasmoid.contextualActions: [
        EditApplicationsAction {
            visible: Plasmoid.immutability !== PlasmaCore.Types.SystemImmutable
        }
    ]
    // Keep the popup open while a drag-out is in flight so the source
    // surface doesn't disappear mid-drag (which would cancel the platform
    // DnD before the drop target accepts it), and while it is kept open
    // (pinned).
    hideOnWindowDeactivate: !isDragInFlight && !(fullRepresentationItem as Views.GridPanel)?.pinned

    // Shared drag source for all app drags — see DragSource.qml.
    readonly property alias dragSource: dragSourceImpl
    readonly property alias isDragInFlight: dragSourceImpl.isDragInFlight
    DragSource { id: dragSourceImpl }

    // GridPanel and the controllers are driven by the applet's controller — the
    // single launcher surface the standalone injects too. No per-variant
    // forwarder to drift out of sync (that lost the runner favourite id once, #200).
    // The launcher's settings are the daemon's (appgridrc), shared and followed
    // live: both launchers look the same, and the daemon's settings window edits
    // them. This applet's own config keeps only its panel button. The
    // controller follows them itself (setConfig), so nothing here builds it
    // before the first open.

    // "Pin to Task Manager" runs in-process via Kicker (needs this applet/corona).
    TaskManagerPinner { source: Plasmoid }


    Component.onCompleted: {
        // One-shot: hand this applet's 1.9 settings and launch lists to the
        // shared files (unless another applet already did), as the center
        // variant does.
        Plasmoid.migrateConfigToStandalone()
    }

    Plasmoid.icon: Plasmoid.configuration.useCustomButtonImage
        ? Plasmoid.configuration.customButtonImage
        : Plasmoid.configuration.icon

    Component {
        id: compactRepresentationComponent
        CompactRepresentation {
            formFactor: Plasmoid.formFactor
            title: Plasmoid.title
            configuration: Plasmoid.configuration
            // Plasma's own launchers (DefaultCompactRepresentation, Kickoff,
            // Kicker) toggle from the state at press time: the press can
            // close the popup (it loses focus) before the click arrives, and
            // toggling then would open it straight again.
            property bool _expandedAtPress: false
            property bool _pressPending: false
            onPressed: {
                _expandedAtPress = appgrid.expanded
                _pressPending = true
            }
            onActivated: {
                if (_pressPending) {
                    _pressPending = false
                    appgrid.expanded = !_expandedAtPress
                } else {
                    Plasmoid.activated() // keyboard
                }
            }
        }
    }

    Component {
        id: fullRepresentationComponent
        Views.GridPanel {
            id: panel
            appletInterface: appgrid
            configuration: Plasmoid.launcherConfig
            plasmoidBridge: Plasmoid.controller
            // The popup's size is its own (Plasma keeps what it is dragged
            // to): the defaults to start, not the window's columns and rows.
            sizedBySettings: false
            opacity: 1.0
            onCloseRequested: appgrid.expanded = false
            onLaunchCloseRequested: appgrid.expanded = false
            // The "settings" header action opens the launcher's settings -
            // the daemon's window, shared with the center variant.
            onConfigureRequested: {
                appgrid.expanded = false
                Plasmoid.configureStandaloneWindow()
            }

            // On Wayland resetState()'s focus request can land before the popup
            // window is mapped and active, and is lost when Plasma activates it.
            // Re-assert search focus once the window is active — once per open,
            // not on every re-activation, so closing a context menu doesn't pull
            // focus from the grid back to the search field (#213).
            property bool _focusSearchOnActivate: false

            function _onOpened() {
                panel.resetState()
                if (Plasmoid.launcherConfig.shakeOnOpen)
                    panel.shakeAllIcons()
                panel._focusSearchOnActivate = !(panel.Window.window && panel.Window.window.active)
            }

            // The full representation is created lazily on the first expand,
            // possibly after expandedChanged already fired (#213).
            Component.onCompleted: {
                if (appgrid.expanded)
                    panel._onOpened()
            }

            Connections {
                target: panel.Window.window
                function onActiveChanged() {
                    if (panel._focusSearchOnActivate && panel.Window.window.active) {
                        panel._focusSearchOnActivate = false
                        panel.focusSearchField()
                    }
                }
            }

            Connections {
                target: appgrid
                function onExpandedChanged() {
                    // Closed a while: plasmashell gives back what the popup freed.
                    Plasmoid.popupShown(appgrid.expanded)
                    if (appgrid.expanded) {
                        panel._onOpened()
                    } else {
                        panel._focusSearchOnActivate = false
                        panel.resetOnClose()
                        // Mirror Plasma's per-instance popupWidth/Height
                        // into our globalConfig so the user's chosen size
                        // survives an alternatives-switch from Kicker /
                        // Kickoff. See #87.
                        Plasmoid.persistPopupSize()
                    }
                }
            }

            Shortcut {
                sequence: "Escape"
                // Esc clears a selection, climbs out of a favourites folder or
                // a menu sub-folder (consumeEscape), and closes the popup once
                // nothing is left to leave - wherever the focus is.
                onActivated: {
                    if (!panel.consumeEscape())
                        appgrid.expanded = false
                }
            }
        }
    }
}
