/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Runs "Pin to Task Manager" in-process for both plasmoid variants. Kicker's
    ContainmentInterface needs a live applet + corona (and handles activities),
    which a separate process can't reach — so the applet emits
    addToTaskManagerRequested (from the panel variant's own menu, or the
    daemon's request over D-Bus) and this turns it into the real addLauncher
    call.

    The one private Plasma module AppGrid still imports, on purpose: no
    public API pins a launcher. One could be built from libplasma's public
    Containment and AppletQuickItem, but it would call the task manager's
    internal addLauncher all the same - a contract Plasma keeps in step with
    Kicker, not with us. Kicker's module is the steadier of the two.
*/

import QtQuick
import org.kde.plasma.private.kicker as Kicker

QtObject {
    id: pinner

    // The root PlasmoidItem — ContainmentInterface resolves the applet/corona
    // through it (same object the menu passed Kicker before).
    required property var applet

    // The applet (Plasmoid): it emits addToTaskManagerRequested. Not the
    // controller, which the center variant never creates.
    required property var source

    // Typed `var`: the namespaced typename trips QML 2's strict property check.
    readonly property var _ci: Kicker.ContainmentInterface {}

    property Connections _conn: Connections {
        target: pinner.source
        function onAddToTaskManagerRequested(desktopFile) {
            if (desktopFile)
                pinner._ci.addLauncher(pinner.applet, Kicker.ContainmentInterface.TaskManager, desktopFile)
        }
    }
}
