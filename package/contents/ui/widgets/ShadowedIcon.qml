/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Kirigami.Icon with an optional soft drop shadow, toggled by the
    iconShadow setting.

    Shadow on:  an IconShadow lies under the icon: its shape, blurred once.
                Callers animate or grab this whole ShadowedIcon, not the
                inner icon.
    Shadow off: the shadow is never created.
*/

pragma ComponentBehavior: Bound

import QtQuick
import org.kde.kirigami as Kirigami

import dev.xarbit.appgrid.models

Item {
    id: root

    // var, not string: KRunner results hand us a QIcon (Qt::DecorationRole)
    // rather than an icon-name string, and Kirigami.Icon.source takes either.
    property var source: ""
    property alias active: icon.active

    required property bool shadowEnabled

    // Bumped (e.g. on a system icon-theme change) to force a reload: the icon
    // name is unchanged, so Kirigami.Icon won't re-resolve on its own. We clear
    // and rebind the source to make it (and the shadow) draw anew with the
    // new theme. See AppFilterModel.iconGeneration.
    property int reloadToken: 0

    // Drawn at this multiple of its size, centred (the Grow hover). Unlike
    // scale, the icon is rendered at the larger size, so it stays sharp
    // instead of a small texture stretched (#227).
    property real grow: 1.0
    onReloadTokenChanged: refresh()

    // Force the icon (and the shadow) to re-resolve: clear then
    // rebind the source. The icon name is unchanged on a theme switch, so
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
        anchors.centerIn: parent
        width: root.width * root.grow
        height: root.height * root.grow
        // At rest Kirigami picks the nearest standard icon size, as everywhere
        // in Plasma; grown, that would pick the smaller one and stretch it.
        roundToIconSize: root.grow === 1.0
        source: root.source
        // No fade from the icon before: a cell or row that shows another
        // app (the search results reuse their rows, the sections' cells
        // change apps as one is dragged along) shows its icon at once
        // instead of blank for a moment - as Plasma's folder view does.
        animated: false
        // Above the shadow, which comes a moment later (async).
        z: 1
    }

    Loader {
        id: shadowLoader
        objectName: "shadowPass"
        anchors.fill: parent
        anchors.topMargin: 2
        anchors.bottomMargin: -2
        active: root.shadowEnabled
        // After the delegate itself, off its frame.
        asynchronous: true
        sourceComponent: IconShadow {
            source: icon.source
            // The size the icon rests at; grown, the shadow is scaled with
            // it instead of blurred anew at every step.
            iconSize: Kirigami.Units.iconSizes.roundedIconSize(Math.min(root.width, root.height))
            scale: root.grow
            // Black, faint: KDE has no shadow colour role, and its own shadows
            // are black at low opacity (KCMUtils' GridDelegate, Plasma's
            // containment handles, KNewStuff).
            opacity: 0.2
        }
    }
}
