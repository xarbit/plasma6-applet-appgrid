/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The launcher's header as the settings make it: the search field, the
    launcher's own strip of buttons (HeaderActionStrip) and what its menu
    lists. At the launcher's real width, so as many buttons fit as there;
    drawn smaller where the page is narrower. Nothing in it can be pressed.
*/

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

import org.kde.kirigami as Kirigami

import "../js/gridmetrics.js" as GridMetrics
import "../js/headeractions.js" as HeaderLogic
import "../js/scale.js" as Scale
import "../widgets"

Item {
    id: preview

    required property var configuration
    required property int revision
    // The icons per row the launcher is wide.
    required property int columns
    // The session actions that can run (SessionControl.availability).
    required property var availability

    // How many buttons stand in the header, and which: the list's line.
    readonly property int count: strip.barItems.length
    readonly property string lastInHeader: strip.menuItems.length > 0 && count > 0 ? strip.barItems[count - 1].id : ""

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
    readonly property real compactHeight: (row.height + 2 * Kirigami.Units.largeSpacing) * _fit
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

            RowLayout {
                id: row
                Layout.fillWidth: true
                spacing: Kirigami.Units.largeSpacing
                QQC2.TextField {
                    objectName: "previewField"
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    readOnly: true
                    focusPolicy: Qt.NoFocus
                    hoverEnabled: false
                    placeholderText: {
                        void preview.revision
                        return preview.configuration.searchPlaceholder || (preview.configuration.enableSearchCommands
                            ? i18nd("dev.xarbit.appgrid", "Search apps or type ? for commands") : i18nd("dev.xarbit.appgrid", "Search apps"))
                    }
                    font.pointSize: Kirigami.Theme.defaultFont.pointSize * 1.3 * preview._look.textScale
                }
                HeaderActionStrip {
                    id: strip
                    objectName: "previewStrip"
                    interactive: false
                    showActionLabels: { void preview.revision; return preview.configuration.showActionLabels }
                    hideMenuButtonLabel: { void preview.revision; return preview.configuration.hideMenuButtonLabel }
                    headerActions: { void preview.revision; return preview.configuration.headerActions }
                    customHeaderActions: { void preview.revision; return preview.configuration.customHeaderActions }
                    buttonsAuto: { void preview.revision; return preview.configuration.headerButtonsAuto }
                    buttonsMax: { void preview.revision; return preview.configuration.headerButtonsMax }
                    menuButtonIcon: { void preview.revision; return preview.configuration.menuButtonIcon }
                    room: HeaderLogic.room(preview._rowWidth, row.spacing, Kirigami.Units.gridUnit * 10)
                    updateChecker: null
                    // What can run; never run from here.
                    sessionActions: ({ availability: preview.availability })
                }
            }

            // What the menu button opens.
            Rectangle {
                Layout.alignment: Qt.AlignRight
                visible: strip.menuEntries.length > 0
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
                        model: strip.menuEntries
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
                                textFormat: Text.PlainText
                                elide: Text.ElideRight
                            }
                        }
                    }
                }
            }
        }
    }
    // Over all of it: a look, not a control.
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.AllButtons
        onWheel: wheel => wheel.accepted = false
    }
}
