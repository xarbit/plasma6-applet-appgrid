/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    How the launcher's views draw their cells and lists: icon size, label
    scale, hover effects, shadows, tooltips, badges, dividers, scroll bars -
    and the icons' moments that reach every grid at once: the shake on open
    (shakeAll) and the Shuffle hover (shuffle). The panel builds one from
    its settings and every view and cell reads it, so a look setting is set
    in one place and passed as one object, and every grid's icons move
    alike (QA 2026-12-15, QA13).
*/

import QtQuick
import org.kde.kirigami as Kirigami

import "../js/constants.js" as Const

QtObject {
    // Icon size in pixels.
    property real iconSize: Kirigami.Units.iconSizes.huge
    // Label font scale, following the size preset (Scale.textScale); 1.0 when
    // text size is decoupled from it (#167).
    property real fontScale: 1.0
    // The hover animation (Const.HoverAnimation).
    property int hoverAnimation: Const.HoverAnimation.None
    // The highlight slides between items only when animations are on.
    readonly property bool animateHighlight: hoverAnimation !== Const.HoverAnimation.None
    property bool shadowEnabled: false
    // Highlight the cell under the mouse (the keyboard cursor always shows).
    property bool hoverHighlight: true
    property bool showTooltips: true
    property bool showDividers: true
    // "Recently Used" / "All Apps" / "Favorites" over the grid's parts.
    property bool showSectionTitles: true
    // The icons' moments at AppGrid's own speed, not Plasma's (none still
    // with animations off).
    property bool iconsOwnSpeed: false
    // The narrower (pre-#177) cell width, for a tighter grid.
    property bool reduceGridSpacing: false
    property bool showScrollbars: true

    // Every icon shown plays its animation once (the shake on open): the
    // app and folder cells of every view listen here.
    signal shakeAll()
    // The apps @p sids bounce once where they show: Ctrl+D's answer.
    signal bounce(var sids)
    // The one Shuffle for every grid: the app cells register with it.
    readonly property IconShuffle shuffle: IconShuffle {}
}
