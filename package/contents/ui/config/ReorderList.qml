/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    A settings list whose rows are put in order by their handle (ReorderGrip):
    the view, all of it shown - the page scrolls -, and its OrderModel. The
    delegate is a plain Item of the row's height, `key` its row's; what the
    handle moves is a child of it.
*/

import QtQuick
import QtQuick.Layouts

import org.kde.kirigami as Kirigami

ListView {
    // The keys, in order.
    readonly property OrderModel order: OrderModel {}

    Layout.fillWidth: true
    Layout.preferredHeight: contentHeight
    interactive: false
    // Up and Down are the handle's; no current row, which would take the
    // focus from it as the rows move.
    keyNavigationEnabled: false
    currentIndex: -1
    model: order
    Accessible.role: Accessible.List
    moveDisplaced: Transition {
        YAnimator {
            duration: Kirigami.Units.longDuration
            easing.type: Easing.InOutQuad
        }
    }
}
