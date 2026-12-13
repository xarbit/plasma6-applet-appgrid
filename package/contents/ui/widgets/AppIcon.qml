/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    An app's icon in a grid cell: the one place that decides how it is drawn
    and how it moves.

    State, set by the cell: the icon (source), whether the pointer is over it
    (hovered), the configured hover animation (hoverAnimation, the
    Const.HoverAnimation values) and a marker the drag shows on it (marker).
    Actions: play() runs the configured animation once (shake-on-open, the
    hover of every animation but Grow); bounce() acknowledges a favourite
    toggle (#193).

    The rule that keeps it sharp at a fractional scale: whatever lasts - the
    Grow hover held while the pointer stays - is drawn at the size it is
    shown (ShadowedIcon.grow), never a scaled texture (#227); only the
    moments that pass (a shake, a bounce, a spin) move the icon by scale and
    rotation. The animations aim at this file's own icon, so nothing outside
    sets properties on it by name, and they are built on first use, not once
    per cell when a screenful opens.

    Shuffle is the grid's (IconShuffle): it swaps the icons cells show, so
    here it is only a source.
*/

pragma ComponentBehavior: Bound

import QtQuick
import org.kde.kirigami as Kirigami

import "../js/constants.js" as Const

Item {
    id: root

    enum Marker {
        None,
        // A favourites drag held over the remove area: dimmed, a ✕ over it.
        Remove,
        // Another favourite dwelled on it long enough to make a folder (#18).
        FoldTarget
    }

    // var: a favourite with no app entry falls back to a QIcon.
    property var source: Const.DEFAULT_ICON
    property bool shadowEnabled: false
    // Bumped on an icon-theme change (see ShadowedIcon.reloadToken).
    property int reloadToken: 0
    property int hoverAnimation: Const.HoverAnimation.None
    property bool hovered: false
    property int marker: AppIcon.Marker.None

    // How much the Grow hover enlarges the icon.
    readonly property real growFactor: 1.3
    readonly property bool _grown: hovered && hoverAnimation === Const.HoverAnimation.Grow

    function play() {
        if (Kirigami.Units.longDuration === 0)
            return
        switch (hoverAnimation) {
        case Const.HoverAnimation.Shake:
            _motion().shake.restart()
            break
        case Const.HoverAnimation.Grow:
            // Held while hovered; on open it pops once.
            if (!hovered)
                _motion().pop.restart()
            break
        case Const.HoverAnimation.Bounce:
            _motion().bounce.restart()
            break
        case Const.HoverAnimation.Spin:
            _motion().spin.restart()
            break
        }
    }

    function bounce() {
        if (Kirigami.Units.longDuration > 0)
            _motion().toggleBounce.restart()
    }

    // The animations, built the first time one is needed.
    function _motion() {
        motionLoader.active = true
        return motionLoader.item as Motion
    }

    ShadowedIcon {
        id: icon
        objectName: "icon"
        anchors.fill: parent
        source: root.source
        reloadToken: root.reloadToken
        shadowEnabled: root.shadowEnabled
        // No icon brighten: the cell's highlight shows the hover (#106).
        active: false
        transformOrigin: Item.Center
        grow: root._grown ? root.growFactor : 1.0
        Behavior on grow {
            enabled: Kirigami.Units.longDuration > 0
            // In quick with a little overshoot, out a touch slower.
            NumberAnimation {
                duration: root._grown ? 150 : 200
                easing.type: root._grown ? Easing.OutBack : Easing.InOutQuad
            }
        }
        // Dimmed under the ✕; gone under the fold marker, which replaces it.
        opacity: root.marker === AppIcon.Marker.FoldTarget ? 0 : root.marker === AppIcon.Marker.Remove ? 0.25 : 1.0
    }

    Loader {
        objectName: "removeMarker"
        anchors.fill: parent
        active: root.marker === AppIcon.Marker.Remove
        sourceComponent: Kirigami.Icon {
            source: "edit-delete-remove"
            color: Kirigami.Theme.negativeTextColor
        }
    }

    Loader {
        objectName: "foldMarker"
        anchors.fill: parent
        active: root.marker === AppIcon.Marker.FoldTarget
        sourceComponent: FoldMarker {
            source: "folder-new"
        }
    }

    // The moments that pass. Each ends where it started (scale 1, rotation 0).
    component Motion: QtObject {
        readonly property SequentialAnimation shake: SequentialAnimation {
            NumberAnimation { target: icon; property: "rotation"; from: 0; to: 8; duration: 50; easing.type: Easing.InOutQuad }
            NumberAnimation { target: icon; property: "rotation"; to: -7; duration: 90; easing.type: Easing.InOutQuad }
            NumberAnimation { target: icon; property: "rotation"; to: 5; duration: 80; easing.type: Easing.InOutQuad }
            NumberAnimation { target: icon; property: "rotation"; to: -3; duration: 70; easing.type: Easing.InOutQuad }
            NumberAnimation { target: icon; property: "rotation"; to: 2; duration: 60; easing.type: Easing.InOutQuad }
            NumberAnimation { target: icon; property: "rotation"; to: 0; duration: 50; easing.type: Easing.OutQuad }
        }
        readonly property SequentialAnimation pop: SequentialAnimation {
            NumberAnimation { target: icon; property: "scale"; from: 1.0; to: 1.2; duration: 150; easing.type: Easing.OutBack }
            NumberAnimation { target: icon; property: "scale"; to: 1.0; duration: 200; easing.type: Easing.InOutQuad }
        }
        readonly property SequentialAnimation bounce: SequentialAnimation {
            NumberAnimation { target: icon; property: "scale"; from: 1.0; to: 0.85; duration: 80; easing.type: Easing.InQuad }
            NumberAnimation { target: icon; property: "scale"; to: 1.15; duration: 120; easing.type: Easing.OutQuad }
            NumberAnimation { target: icon; property: "scale"; to: 0.95; duration: 100; easing.type: Easing.InOutQuad }
            NumberAnimation { target: icon; property: "scale"; to: 1.0; duration: 100; easing.type: Easing.OutQuad }
        }
        readonly property SequentialAnimation spin: SequentialAnimation {
            NumberAnimation { target: icon; property: "rotation"; from: 0; to: 360; duration: 400; easing.type: Easing.InOutCubic }
            PropertyAction { target: icon; property: "rotation"; value: 0 }
        }
        readonly property SequentialAnimation toggleBounce: SequentialAnimation {
            NumberAnimation { target: icon; property: "scale"; from: 1.0; to: 1.2; duration: 110; easing.type: Easing.OutQuad }
            NumberAnimation { target: icon; property: "scale"; to: 1.0; duration: 180; easing.type: Easing.OutBounce }
        }
    }

    Loader {
        id: motionLoader
        objectName: "motion"
        active: false
        sourceComponent: Motion {}
    }
}
