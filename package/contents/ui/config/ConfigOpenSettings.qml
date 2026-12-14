/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Plasma's own config dialog for the widget (both variants). "Configure
    AppGrid…" opens the launcher's settings window instead, which edits
    everything - the shared settings and this widget's button and shortcut
    (AppGridPlugin::openSettingsFromConfigure). This page stays because
    without a config model Plasma disables that action, and in case Plasma
    opens its dialog some other way: it points to the window.
*/

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as QQC2

import org.kde.kcmutils as KCM
import org.kde.kirigami as Kirigami
import org.kde.plasma.plasmoid

KCM.SimpleKCM {
    ColumnLayout {
        Kirigami.InlineMessage {
            Layout.fillWidth: true
            visible: true
            type: Kirigami.MessageType.Information
            text: i18nd("dev.xarbit.appgrid",
                "AppGrid is set up in its own settings window: the launcher, and this widget's icon, text label and shortcut.")
        }
        QQC2.Button {
            Layout.alignment: Qt.AlignHCenter
            text: i18ndc("dev.xarbit.appgrid", "@action:button open the standalone launcher settings window", "Open AppGrid Settings…")
            icon.name: "configure"
            // AppGridPlugin's method; qmllint sees only Plasma::Applet.
            onClicked: Plasmoid.configureStandaloneWindow() // qmllint disable missing-property
        }
    }
}
