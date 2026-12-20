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

    How it moves is IconMotion's, shared with the folder tiles: the Grow
    hover is drawn at the size it is shown (ShadowedIcon.grow), never a
    scaled texture (#227); the moments that pass move the icon by scale and
    rotation and end where they began.

    Shuffle is the panel's (IconShuffle): it swaps the icons cells show, so
    here it is only a source, and a request passed on (shuffleRequested).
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
    // Its moments at AppGrid's own speed (IconMotion.ownSpeed).
    property bool ownSpeed: false
    property bool hovered: false
    property int marker: AppIcon.Marker.None

    // The Shuffle was chosen (IconMotion): the owner swaps the icons.
    signal shuffleRequested()

    function play() {
        motion.play()
    }

    function bounce() {
        motion.bounce()
    }

    function hoverEntered() {
        motion.hoverEntered()
    }

    IconMotion {
        id: motion
        objectName: "iconMotion"
        target: icon
        hoverAnimation: root.hoverAnimation
        ownSpeed: root.ownSpeed
        hovered: root.hovered
        onShuffleRequested: root.shuffleRequested()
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
        grow: motion.grow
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
            Accessible.ignored: true // decorative, as NewAppBadge (F29-DS)
        }
    }

    Loader {
        objectName: "foldMarker"
        anchors.fill: parent
        active: root.marker === AppIcon.Marker.FoldTarget
        sourceComponent: FoldMarker {
            source: "folder-new"
            Accessible.ignored: true
        }
    }
}
