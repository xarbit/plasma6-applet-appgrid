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

    // The applet (Plasmoid): it emits addToTaskManagerRequested. Not the
    // controller, which the center variant never creates.
    required property var source

    // Typed `var`: the namespaced typename trips QML 2's strict property check.
    readonly property var _ci: Kicker.ContainmentInterface {}

    property Connections _conn: Connections {
        target: pinner.source
        function onAddToTaskManagerRequested(desktopFile) {
            // Kicker looks for the task manager in the panel of the item it
            // is given: hand it the task manager's own, which may sit on
            // another panel than this widget (a dock under a top bar).
            const taskManager = pinner.source.taskManagerItem()
            if (desktopFile && taskManager)
                pinner._ci.addLauncher(taskManager, Kicker.ContainmentInterface.TaskManager, desktopFile)
        }
    }
}
