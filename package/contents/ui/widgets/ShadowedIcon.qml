/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Kirigami.Icon with an optional soft drop shadow, toggled by the
    iconShadow setting.

    Shadow on:  a MultiEffect draws the icon with its shadow, and the icon
                itself draws on top of it. The effect's output is not aligned
                to the device pixels the way an icon is, so at a fractional
                scale (1.5, 1.75) its copy of the icon comes out soft; on top,
                the crisp icon covers it and only the shadow shows.
                Callers animate or grab this whole ShadowedIcon, not the
                inner icon.
    Shadow off: the MultiEffect is never created and the icon draws
                itself directly — no per-icon offscreen render pass.
*/

import QtQuick
import QtQuick.Effects
import org.kde.kirigami as Kirigami

Item {
    id: root

    // var, not string: KRunner results hand us a QIcon (Qt::DecorationRole)
    // rather than an icon-name string, and Kirigami.Icon.source takes either.
    property var source: ""
    property alias active: icon.active

    required property bool shadowEnabled

    // Bumped (e.g. on a system icon-theme change) to force a reload: the icon
    // name is unchanged, so Kirigami.Icon won't re-resolve on its own. We clear
    // and rebind the source to make it (and the shadow's MultiEffect texture)
    // re-render with the new theme. See AppFilterModel.iconGeneration.
    property int reloadToken: 0

    // Drawn at this multiple of its size, centred (the Grow hover). Unlike
    // scale, the icon is rendered at the larger size, so it stays sharp
    // instead of a small texture stretched (#227).
    property real grow: 1.0
    onReloadTokenChanged: {
        icon.source = ""
        icon.source = Qt.binding(() => root.source)
    }

    implicitWidth: icon.implicitWidth
    implicitHeight: icon.implicitHeight

    Kirigami.Icon {
        id: icon
        objectName: "crispIcon"
        anchors.centerIn: parent
        width: root.width * root.grow
        height: root.height * root.grow
        // At rest Kirigami picks the nearest standard icon size, as everywhere
        // in Plasma; grown, that would pick the smaller one and stretch it.
        roundToIconSize: root.grow === 1.0
        source: root.source
        // Always drawn, above the shadow pass.
        z: 1
    }

    Loader {
        objectName: "shadowPass"
        anchors.fill: icon
        active: root.shadowEnabled
        sourceComponent: MultiEffect {
            source: icon
            shadowEnabled: true
            shadowColor: "#000000"
            shadowBlur: 0.45
            shadowVerticalOffset: 2
            shadowOpacity: 0.2
        }
    }
}
