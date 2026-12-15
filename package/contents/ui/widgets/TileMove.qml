/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    How a grid's tiles move to their new place - one moved by a drag, and
    the others making room (`move: TileMove {}`, `moveDisplaced: TileMove
    {}`): the one tile move of the launcher (QA 2026-12-15: every animation
    from one place).
*/

import QtQuick
import org.kde.kirigami as Kirigami

Transition {
    NumberAnimation {
        properties: "x,y"
        duration: Kirigami.Units.shortDuration
        easing.type: Easing.OutCubic
    }
}
