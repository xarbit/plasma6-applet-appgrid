/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The bar the launcher's actions stand in as the settings make it, the
    search bar or their own, and what their menu lists. At the launcher's real width, so as many buttons fit as there;
    drawn smaller where the page is narrower. PreviewPage takes the presses.
*/

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

import org.kde.kirigami as Kirigami

import "../controllers"

Item {
    id: preview

    required property var configuration
    required property int revision
    // The icons per row the launcher is wide.
    required property int columns
    // The session actions that can run (SessionControl.availability).
    required property var availability
    // Where they stand: beside the search field, or in a bar of their own;
    // switched off, the search field is alone.
    required property bool beside
    required property bool shown
    readonly property PreviewStrip _strip: beside ? searchBar.strip : ownStrip

    // How many buttons there are, and which: the list's line.
    // Those apart always have theirs: not in the number, nor where the line
    // goes.
    readonly property int count: _strip.countedItems.length
    readonly property string lastWithButton: shown && _strip.menuItems.length > 0 ? _strip.countedItems[_strip.countedItems.length - 1]?.id ?? "" : ""

    GridSizes {
        id: sizes
        preset: { void preview.revision; return preview.configuration.iconSize }
        independentTextSize: { void preview.revision; return preview.configuration.independentTextSize }
        reduceGridSpacing: { void preview.revision; return preview.configuration.reduceGridSpacing }
        columns: preview.columns
    }
    readonly property real _rowWidth: sizes.rowWidth
    // As wide as the launcher's grid, or as its header needs where the
    // buttons are more than fit beside the search field: the launcher grows
    // with them, and the preview showed them cut off (#200). Scaled to the
    // page as a whole.
    readonly property real _contentWidth: Math.max(_rowWidth, beside && shown
        ? searchBar.implicitWidth + Kirigami.Units.gridUnit * 6
        : shown ? ownStrip.implicitWidth : 0)
    readonly property real _fit: Math.min(1, width / frame.width)

    readonly property real _fullHeight: column.implicitHeight + 2 * Kirigami.Units.largeSpacing
    implicitHeight: _fullHeight * _fit
    // Scrolled, the bar alone: its menu is cut off.
    readonly property real compactHeight: ((searchBar.visible ? searchBar.height : ownStrip.height) + 2 * Kirigami.Units.largeSpacing) * _fit
    Accessible.role: Accessible.Graphic
    Accessible.name: i18ndc("dev.xarbit.appgrid", "@info:whatsthis", "Preview of the launcher's actions")

    Rectangle {
        id: frame
        objectName: "previewFrame"
        width: preview._contentWidth + 2 * Kirigami.Units.largeSpacing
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
            width: preview._contentWidth
            spacing: Kirigami.Units.smallSpacing

            PreviewSearchBar {
                id: searchBar
                visible: preview.beside || !preview.shown
                actionsShown: preview.beside && preview.shown
                Layout.fillWidth: true
                configuration: preview.configuration
                revision: preview.revision
                rowWidth: preview._rowWidth
                availability: preview.availability
            }
            PreviewStrip {
                id: ownStrip
                objectName: "previewOwnStrip"
                visible: !preview.beside && preview.shown
                ownBar: true
                Layout.fillWidth: true
                configuration: preview.configuration
                revision: preview.revision
                rowWidth: preview._rowWidth
                availability: preview.availability
            }

            // What the menu button opens.
            Rectangle {
                Layout.alignment: Qt.AlignRight
                visible: preview.shown && preview._strip.menuEntries.length > 0
                // None of its edge where only the bar is left.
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
                        model: preview._strip.menuEntries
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
