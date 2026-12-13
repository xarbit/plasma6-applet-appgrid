/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The applet config model of both variants. The launcher's settings are
    shared by every AppGrid front end (appgridrc) and edited in the daemon's
    settings window, so the Plasma applet config keeps only this applet's panel
    button (icon + label).
    Plasma appends Keyboard Shortcuts and About automatically.
*/

import QtQuick
import org.kde.plasma.configuration

ConfigModel {
    ConfigCategory {
        name: i18ndc("dev.xarbit.appgrid", "@title:group", "General")
        icon: "preferences-desktop-plasma"
        source: "config/ConfigButton.qml"
    }
}
