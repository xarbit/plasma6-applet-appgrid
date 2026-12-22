/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Recently used apps header for the app grid view: one row of the recents,
    most recent first (#216). With no number chosen it shows as many as fit
    its width; with one it shows that many, and when they do not fit the row
    scrolls sideways - arrows at its edges, a sideways wheel or swipe, and it
    follows the keyboard cursor. A vertical wheel over it scrolls the grid.
*/

pragma ComponentBehavior: Bound

import QtQuick
import org.kde.kirigami as Kirigami
import org.kde.plasma.components as PlasmaComponents

import "../controllers"
import "../js/constants.js" as Const
import "../js/wheel.js" as Wheel

Column {
    id: recentHeader

    property var appsModel: null
    // The controller's LaunchStateStore: the recents come from it.
    // GridHost.recentApps: the shown recents, shared with the grid's index.
    property var recentApps: null
    property real cellWidth: 100
    property real cellHeight: 100
    // How the cells draw (CellStyle).
    required property CellStyle cellStyle
    property int currentRecentIndex: -1
    // The number of recents chosen in the settings; 0: as many as fit.
    property int chosenCount: 0

    // How many cells fit the row, and the recents the cursor and the
    // selection can reach: what fits, or the chosen number (scrolling).
    readonly property int fitCount: Math.max(1, Math.floor(width / cellWidth))
    readonly property int reachableCount: chosenCount > 0 ? recentRow.count : Math.min(recentRow.count, fitCount)
    readonly property bool scrollable: chosenCount > 0 && recentRow.count > fitCount
    // The recent at the row's leading edge: what is shown above grid column 0.
    readonly property int firstVisibleIndex: {
        void recentRow.contentX
        const edge = recentRow.effectiveLayoutDirection === Qt.RightToLeft ? recentRow.width - 1 : 1
        return Math.max(0, recentRow.indexAt(recentRow.contentX + edge, recentRow.height / 2))
    }
    property bool gridHasFocus: false
    property bool favoritesActive: false
    property bool hideBottomLabel: false
    // Shared DragSource from the plasmoid root so recent apps can also be
    // dragged out to external targets (taskbar, panel, Dolphin, desktop).
    property DragSource dragSource: null

    signal recentLaunched(string storageId)
    signal contextMenuRequested(string storageId, string desktopFile)

    // Consumer-provided modifier-click handler. Returns true if the click
    // was consumed (Ctrl/Shift+click extending the grid selection); false
    // for a plain click that should fall through to launch. The recents
    // row lives in indices 0 .. recentCount-1 of the unified selection
    // space, so the consumer passes the recent index straight through.
    property var tryModifierClick: function(recentIdx, mouse) { return false }

    // Live selection dictionary the consumer's SelectionState owns —
    // delegates index into it by storageId to drive the selection halo.
    property var selectionSids: ({})
    // The selected storage ids as a list (SelectionState.selectedSids).
    property var multiSelectionSids: []
    property bool multiSelectActive: false
    // The range anchor's app (empty: none, or no selection): a recent can be
    // it, and draws the ring the grid cells draw (review 2026-12-14, F24-DS).
    property string anchorSid: ""

    // Parallel URL / icon lists for the current selection, used by the
    // drag handler so dropping a recent that's part of a multi-selection
    // carries the full bundle to the target.
    property list<string> multiSelectionUrls: []
    property list<string> multiSelectionIcons: []

    spacing: Kirigami.Units.smallSpacing

    SectionLabel {
        objectName: "recentsTitle"
        visible: recentHeader.cellStyle.showSectionTitles
        leftPadding: Kirigami.Units.largeSpacing
        text: i18nd("dev.xarbit.appgrid", "Recently Used")
    }

    // The context menu of the recent at @p index, as a right click opens it
    // (the menu key on a highlighted recent). False if there is none.
    // @p host: told where, so the menu opens at the cell (GridHost).
    function openMenuAt(index, host) {
        const recent = recentRow.itemAtIndex(index) as RecentCell
        if (!recent)
            return false
        if (host)
            host.menuAnchorRequested(recent, 0, recent.height)
        recentHeader.contextMenuRequested(recent.storageId, recent.desktopFile)
        return true
    }

    // Page forward (1) or back (-1) by what fits, less one so the edge cell
    // stays in view.
    function _page(direction) {
        const step = Math.max(1, recentHeader.fitCount - 1)
        const target = Math.max(0, Math.min(recentRow.count - 1, recentHeader.firstVisibleIndex + direction * step))
        recentRow.positionViewAtIndex(target, ListView.Beginning)
    }

    function _scrollBy(pixels) {
        const minX = recentRow.originX
        const maxX = recentRow.originX + Math.max(0, recentRow.contentWidth - recentRow.width)
        recentRow.contentX = Math.max(minX, Math.min(maxX, recentRow.contentX + pixels))
    }

    onCurrentRecentIndexChanged: if (currentRecentIndex >= 0) recentRow.positionViewAtIndex(currentRecentIndex, ListView.Contain)

    // One recent: a cell that answers like the grid's, and the menu key's
    // way to its app (openMenuAt).
    component RecentCell: Item {
        id: recentDelegate
        required property int index
        required property string storageId
        required property string name
        required property string iconName
        required property string genericName
        required property string comment
        required property string installSource
        required property string desktopFile
        width: recentHeader.cellWidth
        height: recentHeader.cellHeight
        // Under the keyboard cursor: drawn, and said (F28-SO).
        readonly property bool keyboardCurrent: recentHeader.currentRecentIndex === recentDelegate.index && recentHeader.gridHasFocus

        GridHighlight {
            cellWidth: recentHeader.cellWidth
            cellHeight: recentHeader.cellHeight
            visible: recentDelegate.keyboardCurrent
        }

        AppIconDelegate {
            id: recentIcon
            anchors.fill: parent
            keyboardCurrent: recentDelegate.keyboardCurrent
            appName: recentDelegate.name
            appIcon: recentDelegate.iconName || Const.DEFAULT_ICON
            iconGeneration: recentHeader.appsModel ? recentHeader.appsModel.iconGeneration : 0
            appGenericName: recentDelegate.genericName
            appComment: recentDelegate.comment
            installSource: recentDelegate.installSource
            cellStyle: recentHeader.cellStyle
            storageId: recentDelegate.storageId
            desktopFile: recentDelegate.desktopFile
            dragSource: recentHeader.dragSource
            selected: recentHeader.multiSelectActive
                      && !!recentHeader.selectionSids[recentDelegate.storageId]
            selectionAnchor: recentHeader.multiSelectActive && recentHeader.anchorSid !== ""
                             && recentHeader.anchorSid === recentDelegate.storageId
            multiSelectionSids: selected ? recentHeader.multiSelectionSids : []
            multiSelectionUrls: selected ? recentHeader.multiSelectionUrls : []
            multiSelectionIcons: selected ? recentHeader.multiSelectionIcons : []
            onClicked: function(mouse) {
                if (mouse.button === Qt.RightButton) {
                    recentHeader.contextMenuRequested(recentDelegate.storageId, recentDelegate.desktopFile)
                    return
                }
                if (recentHeader.tryModifierClick(recentDelegate.index, mouse))
                    return
                recentHeader.recentLaunched(recentDelegate.storageId)
            }
        }
    }

    Item {
        width: parent.width
        height: recentHeader.cellHeight

    ListView {
        id: recentRow
        objectName: "recentRow"
        // A list with a name, as every other list (review 2026-12-14 second
        // round, F21-MI).
        Accessible.role: Accessible.List
        Accessible.name: i18nd("dev.xarbit.appgrid", "Recently Used")
        anchors.fill: parent
        orientation: ListView.Horizontal
        clip: true
        model: recentHeader.recentApps
        // Swipe and drag-scroll only when there is more than fits; as many as
        // fit (automatic) never scrolls.
        interactive: recentHeader.scrollable
        boundsBehavior: Flickable.StopAtBounds

        ScrollBehavior on contentX {
            active: !recentRow.moving
        }

        // Only a sideways wheel (a touchpad, or Shift with a wheel) scrolls the
        // row; a vertical one is left to the grid.
        WheelHandler {
            enabled: recentHeader.scrollable
            orientation: Qt.Horizontal
            onWheel: wheel => recentHeader._scrollBy(-Wheel.pixels(wheel.pixelDelta, wheel.angleDelta).x)
        }

            delegate: RecentCell {}
    }

        // Beside the row, not in it: a ListView's children scroll with it.
        PlasmaComponents.ToolButton {
            objectName: "recentScrollLeft"
            anchors { left: parent.left; verticalCenter: parent.verticalCenter }
            visible: recentHeader.scrollable && (recentRow.effectiveLayoutDirection === Qt.RightToLeft ? !recentRow.atXEnd : !recentRow.atXBeginning)
            icon.name: "arrow-left"
            focusPolicy: Qt.NoFocus
            z: 1
            onClicked: recentHeader._page(recentRow.effectiveLayoutDirection === Qt.RightToLeft ? 1 : -1)
            Accessible.name: i18nd("dev.xarbit.appgrid", "Scroll recently used left")
            // Icon-only: the name on hover too (review 2026-12-13, F24-MI).
            PlasmaComponents.ToolTip.text: Accessible.name
            PlasmaComponents.ToolTip.visible: hovered
            PlasmaComponents.ToolTip.delay: Kirigami.Units.toolTipDelay
        }
        PlasmaComponents.ToolButton {
            objectName: "recentScrollRight"
            anchors { right: parent.right; verticalCenter: parent.verticalCenter }
            visible: recentHeader.scrollable && (recentRow.effectiveLayoutDirection === Qt.RightToLeft ? !recentRow.atXBeginning : !recentRow.atXEnd)
            icon.name: "arrow-right"
            focusPolicy: Qt.NoFocus
            z: 1
            onClicked: recentHeader._page(recentRow.effectiveLayoutDirection === Qt.RightToLeft ? -1 : 1)
            Accessible.name: i18nd("dev.xarbit.appgrid", "Scroll recently used right")
            // Icon-only: the name on hover too (review 2026-12-13, F24-MI).
            PlasmaComponents.ToolTip.text: Accessible.name
            PlasmaComponents.ToolTip.visible: hovered
            PlasmaComponents.ToolTip.delay: Kirigami.Units.toolTipDelay
        }
    }

    HorizontalDivider {
        width: parent.width
        opacity: recentHeader.cellStyle.showDividers ? 1 : 0
    }

    SectionLabel {
        objectName: "gridTitle"
        visible: !recentHeader.hideBottomLabel && recentHeader.cellStyle.showSectionTitles
        leftPadding: Kirigami.Units.largeSpacing
        text: recentHeader.favoritesActive
              ? i18nd("dev.xarbit.appgrid", "Favorites")
              : i18nd("dev.xarbit.appgrid", "All Apps")
    }

    Item { width: 1; height: Kirigami.Units.smallSpacing }
}
