/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The one programmatic scroll of the launcher (QA 2026-12-15: every
    animation from one place): `ScrollBehavior on contentX {}` eases a row
    to where it is sent - the category tabs to the selected one, the recents
    row by its arrows. Plasma's long duration; off with animations off, and
    while the owner says not now (active: false - a drag-scroll, a jump
    that must land at once).
*/

import QtQuick
import org.kde.kirigami as Kirigami

import "../js/motion.js" as Motion

Behavior {
    // The owner's say: false while the row must follow at once.
    property bool active: true

    enabled: active && Motion.on(Kirigami.Units.longDuration)
    NumberAnimation {
        duration: Kirigami.Units.longDuration
        easing.type: Easing.OutCubic
    }
}
