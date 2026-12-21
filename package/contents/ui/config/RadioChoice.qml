/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    A radio button that shows what is stored: the host binds `chosen` and
    writes in `picked`. A plain one is checked and unchecked by its group,
    which ends the bindings - a Reset then showed nothing.
*/

import QtQuick
import QtQuick.Controls as QQC2

QQC2.RadioButton {
    id: choice

    property bool chosen: false
    signal picked()

    autoExclusive: false
    checked: chosen
    onClicked: {
        picked()
        checked = Qt.binding(() => choice.chosen)
    }
}
