/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Kirigami.Icon with an optional soft drop shadow, toggled by the
    iconShadow setting.

    Shadow on:  a MultiEffect draws the icon with its shadow, and the icon
                itself draws on top of it. The effect's output is not aligned
                to the device pixels the way an icon is, so at a fractional
                scale (1.5, 1.75) its copy of the icon comes out soft; on top,
                the crisp icon covers it and only the shadow shows. Callers
                animate or grab this whole ShadowedIcon, not the inner icon.
    Shadow off: the MultiEffect is never created and the icon draws
                itself directly — no per-icon offscreen render pass.
*/

pragma ComponentBehavior: Bound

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
    onReloadTokenChanged: refresh()

    // Force the icon (and the shadow's MultiEffect texture) to re-resolve: clear
    // then rebind the source. The icon name is unchanged on a theme switch, so
    // Kirigami.Icon won't re-resolve on its own (reloadToken bumps this).
    function refresh() {
        icon.source = ""
        icon.source = Qt.binding(() => root.source)
    }

    implicitWidth: icon.implicitWidth
    implicitHeight: icon.implicitHeight

    Kirigami.Icon {
        id: icon
        objectName: "crispIcon"
        anchors.fill: parent
        source: root.source
        // Always drawn, above the shadow pass: the crisp icon, at once and
        // while the (async) MultiEffect builds off-frame.
        z: 1
    }

    Loader {
        id: shadowLoader
        objectName: "shadowPass"
        anchors.fill: icon
        active: root.shadowEnabled
        // Build the offscreen shadow pass off the scroll frame — it is the heavy
        // part of the delegate, so deferring it keeps scrolling smooth.
        asynchronous: true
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
