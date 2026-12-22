/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    What stands beside the search field: the header's actions, unless they
    have a bar of their own (#221), making room on search for the current
    result's icon. The search field reads `animRunning` (hide its clear button
    mid-animation), its row `fixedHeight`.
*/

import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Item {
    id: slot

    // Panel state.
    property bool isSearching: false
    property bool showSearchResults: false
    property string currentResultIcon: ""
    property real densityScale: 1.0
    property bool iconShadow: false
    // The action strip (ActionStrip); null when it is not here.
    property Component strip: null
    readonly property ActionStrip stripItem: stripLoader.item as ActionStrip

    // Mid-animation flag (search field hides its X while the slot resizes).
    readonly property alias animRunning: slotAnim.running
    // As high as the higher of the strip and the icon, whichever shows, and
    // also while neither does: the row keeps this much from the start, or the
    // field moves down as the icon comes with the first letter.
    readonly property real fixedHeight: Math.max(stripItem ? stripItem.implicitHeight : 0, _iconReservation)

    // Animates its allocated width between the strip's natural width (idle)
    // and the search-result icon's width (searching). Behavior on
    // Layout.preferredWidth turns what would be a hard reflow jump on the
    // first keystroke into a smooth shrink, while leaving zero dead space at
    // the steady state.
    // Empty it takes no spacing beside the search field either.
    readonly property bool _iconShown: showSearchResults && currentResultIcon !== ""
    visible: !!strip || _iconShown
    Layout.preferredHeight: fixedHeight
    // Whole pixels, as the icon is drawn: a fractional one (medium icons
    // scale it to 28.8) grew the row to 29 as the icon came, and the field
    // moved (review 2026-12-22, F4).
    readonly property real _iconReservation: Math.round(Kirigami.Units.iconSizes.medium * densityScale)
    Layout.preferredWidth: isSearching
        ? (_iconShown ? _iconReservation : 0)
        : stripItem ? stripItem.implicitWidth : 0
    Behavior on Layout.preferredWidth {
        NumberAnimation {
            id: slotAnim
            duration: Kirigami.Units.shortDuration
            easing.type: Easing.OutQuart
        }
    }
    clip: true

    Loader {
        id: stripLoader
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        // `visible: false` (not opacity:0) so the buttons stop hit-testing —
        // hovering the empty slot mid-animation otherwise pops their tooltips.
        visible: !slot.isSearching
        sourceComponent: slot.strip
    }

    // Current search-result icon, shown in place of the power buttons while
    // searching. Fixed size — a fillHeight icon rounds to different standard
    // sizes as the header reflows, making it visibly jump.
    ShadowedIcon {
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        width: slot._iconReservation
        height: slot._iconReservation
        visible: slot._iconShown
        source: slot.currentResultIcon
        shadowEnabled: slot.iconShadow
    }
}
