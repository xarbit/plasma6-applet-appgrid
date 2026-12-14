/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    A grid cell's name under its icon - an app's or a folder's, one label for
    both tiles (review 2026-12-14, R1-DS (F2): each built its own). Always
    two lines high, so every cell is the same height and the icons stay in
    line whether a name takes one line or two (Kickoff's KickoffGridDelegate).
    The name comes from a desktop entry any app can install, or the user's
    folder name: never markup.
*/

import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.components as PlasmaComponents

PlasmaComponents.Label {
    required property var cellStyle

    Layout.fillWidth: true
    Layout.preferredHeight: lineCount === 1 ? implicitHeight * 2 : implicitHeight
    verticalAlignment: Text.AlignTop
    horizontalAlignment: Text.AlignHCenter
    textFormat: Text.PlainText
    font.pointSize: Kirigami.Theme.defaultFont.pointSize * cellStyle.fontScale
    elide: Text.ElideRight
    maximumLineCount: 2
    wrapMode: Text.Wrap
}
