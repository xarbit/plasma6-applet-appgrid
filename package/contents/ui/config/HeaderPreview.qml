/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The launcher's header as the settings make it (PreviewHeader), and what
    its menu lists. At the launcher's real width, so as many buttons fit as there;
    drawn smaller where the page is narrower. PreviewPage takes the presses.
*/

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

import org.kde.kirigami as Kirigami

import "../js/gridmetrics.js" as GridMetrics
import "../js/scale.js" as Scale

Item {
    id: preview

    required property var configuration
    required property int revision
    // The icons per row the launcher is wide.
    required property int columns
    // The session actions that can run (SessionControl.availability).
    required property var availability

    // How many buttons stand in the header, and which: the list's line.
    readonly property int count: header.strip.barItems.length
    readonly property string lastInHeader: header.strip.menuItems.length > 0 && count > 0 ? header.strip.barItems[count - 1].id : ""

    readonly property var _look: {
        void revision
        const c = configuration
        return { iconSize: c.iconSize, textScale: Scale.textScale(c.iconSize, c.independentTextSize), reduced: c.reduceGridSpacing }
    }
    // GridPanel's panelWidth, without its margins.
    readonly property real _rowWidth: columns * GridMetrics.labelledCellWidth(
        GridMetrics.iconSize(_look.iconSize, Kirigami.Units.iconSizes), Kirigami.Units.gridUnit, Kirigami.Units.smallSpacing,
        _look.textScale, _look.reduced)
    readonly property real _fit: Math.min(1, width / frame.width)

    readonly property real _fullHeight: column.implicitHeight + 2 * Kirigami.Units.largeSpacing
    implicitHeight: _fullHeight * _fit
    // Scrolled, the header alone: its menu is cut off.
    readonly property real compactHeight: (header.height + 2 * Kirigami.Units.largeSpacing) * _fit
    Accessible.role: Accessible.Graphic
    Accessible.name: i18ndc("dev.xarbit.appgrid", "@info:whatsthis", "Preview of the launcher's header")

    Rectangle {
        id: frame
        width: preview._rowWidth + 2 * Kirigami.Units.largeSpacing
        height: preview.height > 0 ? Math.min(preview._fullHeight, preview.height / preview._fit) : preview._fullHeight
        clip: true
        x: (preview.width - width * preview._fit) / 2
        scale: preview._fit
        transformOrigin: Item.TopLeft
        radius: Kirigami.Units.cornerRadius
        color: Kirigami.Theme.backgroundColor
        border.width: 1
        border.color: Qt.alpha(Kirigami.Theme.textColor, 0.25)

        ColumnLayout {
            id: column
            x: Kirigami.Units.largeSpacing
            y: Kirigami.Units.largeSpacing
            width: preview._rowWidth
            spacing: Kirigami.Units.smallSpacing

            PreviewHeader {
                id: header
                Layout.fillWidth: true
                configuration: preview.configuration
                revision: preview.revision
                rowWidth: preview._rowWidth
                availability: preview.availability
            }

            // What the menu button opens.
            Rectangle {
                Layout.alignment: Qt.AlignRight
                visible: header.strip.menuEntries.length > 0
                // None of its edge where only the header is left.
                opacity: preview.height > preview.compactHeight + 1 ? 1 : 0
                implicitWidth: entries.implicitWidth + 2 * Kirigami.Units.largeSpacing
                implicitHeight: entries.implicitHeight + 2 * Kirigami.Units.smallSpacing
                radius: Kirigami.Units.cornerRadius
                color: Kirigami.Theme.backgroundColor
                border.width: 1
                border.color: Qt.alpha(Kirigami.Theme.textColor, 0.25)
                ColumnLayout {
                    id: entries
                    x: Kirigami.Units.largeSpacing
                    y: Kirigami.Units.smallSpacing
                    spacing: Kirigami.Units.smallSpacing
                    Repeater {
                        model: header.strip.menuEntries
                        delegate: RowLayout {
                            id: entry
                            required property var modelData
                            spacing: Kirigami.Units.smallSpacing
                            Kirigami.Icon {
                                implicitWidth: Kirigami.Units.iconSizes.small
                                implicitHeight: implicitWidth
                                source: entry.modelData.icon
                            }
                            QQC2.Label {
                                Layout.maximumWidth: Kirigami.Units.gridUnit * 14
                                text: entry.modelData.text
                                Accessible.ignored: true
                                textFormat: Text.PlainText
                                elide: Text.ElideRight
                            }
                        }
                    }
                }
            }
        }
    }
}
