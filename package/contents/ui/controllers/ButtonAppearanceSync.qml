/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The panel button's icon and text label, for the daemon's settings window
    to show and edit (#191), in both plasmoid variants: the applet keeps a
    copy the daemon reads over D-Bus, and the window's edits come back as
    setButtonAppearanceRequested, written into the applet's own config.
*/

import QtQuick

QtObject {
    id: sync

    // The applet (Plasmoid): holds the D-Bus copy and emits the window's edits.
    required property var applet
    // Its configuration, where the button lives.
    required property var configuration

    readonly property var appearance: ({
        "icon": sync.configuration.icon,
        // Stringify: customButtonImage is a url, which has no D-Bus type - a raw
        // QUrl in the a{sv} map breaks marshalling.
        "customButtonImage": String(sync.configuration.customButtonImage),
        "useCustomButtonImage": sync.configuration.useCustomButtonImage,
        "menuLabel": sync.configuration.menuLabel
    })
    onAppearanceChanged: applet.updateButtonAppearanceCache(appearance)
    Component.onCompleted: applet.updateButtonAppearanceCache(appearance)

    property Connections _edits: Connections {
        target: sync.applet
        function onSetButtonAppearanceRequested(values) {
            if (values.icon !== undefined)
                sync.configuration.icon = values.icon
            if (values.customButtonImage !== undefined)
                sync.configuration.customButtonImage = values.customButtonImage
            if (values.useCustomButtonImage !== undefined)
                sync.configuration.useCustomButtonImage = values.useCustomButtonImage
            if (values.menuLabel !== undefined)
                sync.configuration.menuLabel = values.menuLabel
        }
    }
}
