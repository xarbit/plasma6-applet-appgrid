/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Root plasmoid item for the center variant: just the panel icon. Activating it
    toggles the standalone `appgrid` daemon's window over D-Bus (launching the
    daemon if needed) — the launcher window runs in its own process so KWin can
    animate it with any window open/close effect, like KRunner. See src/standalone
    and AppGridPlugin::toggleStandaloneWindow().
*/

import QtQuick
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.plasmoid

import "controllers"
import "widgets"

PlasmoidItem {
    id: appgrid

    compactRepresentation: compactRepresentationComponent
    fullRepresentation: Item {}
    preferredRepresentation: compactRepresentation

    activationTogglesExpanded: false

    // "Edit Applications…" in the icon's right-click menu, as Kickoff has it;
    // not on a system-locked desktop.
    Plasmoid.contextualActions: [
        EditApplicationsAction {
            visible: Plasmoid.immutability !== PlasmaCore.Types.SystemImmutable
        }
    ]

    // The launcher's settings live in its own window (the daemon): opened from
    // the gear in the launcher header, or the widget's "Configure AppGrid…",
    // which AppGridPlugin points at that window.

    ConfigCache { id: cfg; source: Plasmoid.configuration }

    Plasmoid.icon: cfg.useCustomButtonImage ? cfg.customButtonImage : cfg.icon


    Component.onCompleted: {
        // One-shot: hand the user's existing settings to the daemon's appgridrc.
        // AppGridPlugin's method; qmllint sees only Plasma::Applet.
        Plasmoid.migrateConfigToStandalone() // qmllint disable missing-property
    }

    Component {
        id: compactRepresentationComponent
        CompactRepresentation {
            formFactor: Plasmoid.formFactor
            title: Plasmoid.title
            configuration: Plasmoid.configuration
            preloadOnHover: true
            // AppGridPlugin's method; qmllint sees only Plasma::Applet.
            onActivated: Plasmoid.toggleStandaloneWindow() // qmllint disable missing-property
        }
    }

    Connections {
        target: Plasmoid
        // AppGridPlugin's method; qmllint sees only Plasma::Applet.
        function onActivated() { Plasmoid.toggleStandaloneWindow() } // qmllint disable missing-property
    }

    // Runs the daemon's "Pin to Task Manager" in this applet's process (it has the
    // corona Kicker needs); the daemon reaches us via the plasmoid D-Bus helper.
    TaskManagerPinner { applet: appgrid; source: Plasmoid }
}
