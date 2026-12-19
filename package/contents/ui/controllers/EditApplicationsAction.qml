/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    "Edit Applications…" in the panel icon's right-click menu, as Kickoff
    and Kicker offer it: opens the menu editor (kmenuedit) at its root. Both
    widget variants add it to Plasmoid.contextualActions; each hides it on
    a system-locked desktop, where the menu cannot be edited.
*/

import org.kde.plasma.core as PlasmaCore
import dev.xarbit.appgrid.models

PlasmaCore.Action {
    text: i18ndc("dev.xarbit.appgrid", "@action:inmenu", "Edit Applications…")
    icon.name: "kmenuedit"
    onTriggered: menuEditor.open()

    readonly property MenuEditor menuEditor: MenuEditor {}
}
