/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The sizes that follow from the settings - an app's icon, the text's scale,
    a cell and a row of them -, for the launcher and for the previews of it in
    the settings: both ask here, so a preview is as wide as the launcher.
*/

import QtQuick

import org.kde.kirigami as Kirigami

import "../js/gridmetrics.js" as GridMetrics
import "../js/scale.js" as Scale

QtObject {
    // The settings iconSize, independentTextSize and reduceGridSpacing.
    property int preset: 2
    property bool independentTextSize: false
    property bool reduceGridSpacing: false
    property int columns: 1

    readonly property real icon: GridMetrics.iconSize(preset, Kirigami.Units.iconSizes)
    readonly property real textScale: Scale.textScale(preset, independentTextSize)
    readonly property real cellWidth: GridMetrics.labelledCellWidth(icon, Kirigami.Units.gridUnit, Kirigami.Units.smallSpacing,
                                                                    textScale, reduceGridSpacing)
    readonly property real cellHeight: GridMetrics.labelledCellHeight(icon, Kirigami.Units.gridUnit, Kirigami.Units.smallSpacing, textScale)
    // A row of apps, the panel's margins aside.
    readonly property real rowWidth: cellWidth * columns
}
