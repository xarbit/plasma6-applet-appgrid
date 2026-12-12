/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Root plasmoid item: panel icon + native Plasma popup.
    Opens near the panel icon, like Kickoff.
*/

import QtQuick
import org.kde.plasma.plasmoid

import "controllers"
import "widgets"
import "views" as Views

PlasmoidItem {
    id: appgrid

    compactRepresentation: compactRepresentationComponent
    fullRepresentation: fullRepresentationComponent
    preferredRepresentation: compactRepresentation

    activationTogglesExpanded: true
    // Keep the popup open while a drag-out is in flight so the source surface
    // doesn't disappear mid-drag (which would cancel the platform DnD before
    // the drop target accepts it).
    hideOnWindowDeactivate: !isDragInFlight

    // Shared drag source for all app drags — see DragSource.qml.
    readonly property alias dragSource: dragSourceImpl
    readonly property alias isDragInFlight: dragSourceImpl.isDragInFlight
    DragSource { id: dragSourceImpl }

    // GridPanel and the controllers are driven by the applet's controller — the
    // single launcher surface the standalone injects too. No per-variant
    // forwarder to drift out of sync (that lost the runner favourite id once, #200).
    PlasmoidConfigSync {
        configuration: Plasmoid.configuration
        updateChecker: Plasmoid.controller.updateChecker
        bridge: Plasmoid.controller
    }

    // "Pin to Task Manager" runs in-process via Kicker (needs this applet/corona).
    TaskManagerPinner { applet: appgrid; source: Plasmoid }

    Component.onCompleted: {
        // Move this applet's old per-applet hidden/recent/launch-count
        // lists into the shared store, so the panel and center share one list.
        Plasmoid.migrateLaunchState()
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
            configuration: Plasmoid.configuration
            plasmoidBridge: Plasmoid.controller
            sysInfoProvider: () => Plasmoid.systemInfo()
            opacity: 1.0
            onCloseRequested: appgrid.expanded = false
            onLaunchCloseRequested: appgrid.expanded = false
            // The "settings" header action opens the applet's own Plasma config
            // dialog (the panel variant configures via System Settings) (#191).
            onConfigureRequested: Plasmoid.internalAction("configure").trigger()

            // On Wayland resetState()'s focus request can land before the popup
            // window is mapped and active, and is lost when Plasma activates it.
            // Re-assert search focus once the window is active — once per open,
            // not on every re-activation, so closing a context menu doesn't pull
            // focus from the grid back to the search field (#213).
            property bool _focusSearchOnActivate: false

            function _onOpened() {
                panel.resetState()
                if (Plasmoid.configuration.shakeOnOpen)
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
                // Yield to an open folder (a Shortcut outranks a grid's Keys
                // handler): Esc climbs out of a favourites folder or a menu
                // sub-folder first, the popup closes once nothing is left to leave.
                enabled: !panel.drillCanGoBack
                onActivated: {
                    if (!panel.consumeEscape())
                        appgrid.expanded = false
                }
            }
        }
    }
}
