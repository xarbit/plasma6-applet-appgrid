/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The applet config model of both variants. "Configure AppGrid…" opens the
    launcher's settings window instead (AppGridPlugin::openSettingsFromConfigure),
    which edits the panel button and the widget's shortcut too. This model
    stays: without one Plasma disables that action (ConfigOpenSettings.qml
    only points to the window).
*/

import QtQuick
import org.kde.plasma.configuration

ConfigModel {
    ConfigCategory {
        name: i18ndc("dev.xarbit.appgrid", "@title:group", "General")
        icon: "preferences-desktop-plasma"
        source: "config/ConfigOpenSettings.qml"
    }
}
