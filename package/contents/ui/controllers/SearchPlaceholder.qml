/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    What the empty search field says: the user's own words (#212), or the
    default, which names t: where commands are on. For the launcher's
    field, the settings' preview of it and the box the words are typed in.
*/

import QtQuick

QtObject {
    // The settings searchPlaceholder and enableSearchCommands.
    property string own: ""
    property bool commands: true

    readonly property string standard: commands ? i18nd("dev.xarbit.appgrid", "Search apps, or t: to run a command")
                                                : i18nd("dev.xarbit.appgrid", "Search apps")
    readonly property string text: own || standard
}
