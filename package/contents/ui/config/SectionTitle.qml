/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The title of a group of settings, at the left. A Kirigami.FormLayout
    centers the title it makes from a section's label, so this is the
    section itself: it has no label and spans both columns. In a page laid
    out by its own columns it is a heading like any other.
*/

import QtQuick
import QtQuick.Layouts

import org.kde.kirigami as Kirigami

Kirigami.Heading {
    Kirigami.FormData.isSection: true
    Layout.fillWidth: true
    topPadding: Kirigami.Units.largeSpacing * 2
    level: 3
    type: Kirigami.Heading.Type.Primary
    wrapMode: Text.WordWrap
    textFormat: Text.PlainText
}
