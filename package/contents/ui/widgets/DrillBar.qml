/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Shared drill header for the in-place folder views (favourites #18, menu #201):
    a Back button and the levels between the top one and the open folder,
    every one a crumb to go to (the model's trail, when it has one; the top
    level is Back's, and the tab's own). While a drag is in flight, hovering the
    header highlights it and, after a short dwell, springs back one level so
    the item can be sorted (or dropped) in the parent; held on a crumb, it
    goes to that level. A direct drop on the header takes the member out of
    the open folder (editable views only); on a crumb, it is moved to that
    level while the menu is arranged here (menuEditable). A favourites
    folder is one level deep: no crumbs.

    Driven by any navigable grouped model that exposes canGoBack /
    currentPath / currentFolderName / goBack(); the crumbs by its trail /
    goTo(), if it has them, and their drops by acceptsApps() / moveApps() /
    moveFolderInto().
*/

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

import org.kde.kirigami as Kirigami
import org.kde.plasma.components as PlasmaComponents

import "../js/themecolors.js" as ThemeColors
import "../js/constants.js" as Const

Item {
    id: bar

    property var model: null
    property var dragSource: null
    property bool editable: false
    // The menu, arranged here: a drop on a crumb moves the dragged apps or
    // group there, from where they came from (fromPath: the grid's, null
    // for a drag of no cell of it).
    property bool menuEditable: false
    property var fromPath: null

    signal removeMemberRequested(string sid)
    // Back or a level clicked, before it goes there: no key's level
    // change - as for a swipe back, the grid selects nothing for it.
    signal levelClicked()

    // Spring-loaded back: a drag must dwell over the header before it
    // navigates up, so a quick pass-through doesn't.
    readonly property int springDwellMs: Const.DRAG_DWELL_MS
    property bool _springArmed: false
    // An own drag is over the header: held on, it keeps going up, a level a
    // dwell, as far as there is to go.
    property bool _dragInside: false

    visible: !!model && model.canGoBack
    implicitHeight: visible ? row.implicitHeight : 0

    // Drag-over highlight (feedback during the dwell).
    Rectangle {
        anchors.fill: parent
        radius: Kirigami.Units.cornerRadius
        color: ThemeColors.tint(Kirigami.Theme.highlightColor, 0.25)
        opacity: bar._springArmed ? 1 : 0
        FadeBehavior on opacity {}
    }

    // Every app the drag carries: a multi-selection moves as a whole.
    function _draggedSids() {
        return bar.dragSource ? bar.dragSource.draggedStorageIds : []
    }
    // Take the dragged members out of the open favourites folder.
    function _takeOut() {
        for (const sid of bar._draggedSids())
            bar.removeMemberRequested(sid)
    }
    // Dropped on a crumb: true when it took the drop.
    function _dropOnLevel(path) {
        if (!bar.menuEditable || bar.fromPath === null || path === bar.fromPath)
            return false
        const group = bar.dragSource.sourceFolderId
        if (group.length > 0) {
            if (path === group)
                return false
            return bar.model.moveFolderInto(group, path)
        }
        if (!bar.model.acceptsApps(path))
            return false
        return bar.model.moveApps(Array.from(bar._draggedSids()).filter(sid => !!sid), bar.fromPath, path)
    }

    // Where a drag over the header is: a crumb's level (its path), or
    // undefined for the rest - the Back button, the name, the gaps.
    property var _hoverPath: undefined
    // Gone to a crumb's level: the dwell waits until the drag leaves the
    // header or goes on to another crumb - a hand never holds quite still,
    // and it climbed past the level just chosen.
    property bool _landed: false
    property var _landedPath: undefined
    // The crumb's level under @p x, @p y (the header's coordinates).
    function _crumbAt(x, y) {
        for (let i = 0; i < crumbs.count; ++i) {
            const crumb = crumbs.itemAt(i) as Crumb
            const button = crumb ? crumb.button : null
            if (button && button.contains(button.mapFromItem(bar, x, y)))
                return crumb.path
        }
        return undefined
    }
    // The drag moved to @p path (a crumb's, or undefined): its dwell starts
    // anew there.
    function _hoverAt(path) {
        if (bar._landed && (path === undefined || path === bar._landedPath))
            return
        bar._landed = false
        if (path === bar._hoverPath && dwellTimer.running)
            return
        bar._hoverPath = path
        bar._springArmed = path === undefined
        dwellTimer.restart()
    }

    Timer {
        id: dwellTimer
        interval: bar.springDwellMs
        onTriggered: {
            bar._springArmed = false
            if (!bar.model)
                return
            // Held on a crumb: to that level, once.
            if (bar._hoverPath !== undefined) {
                const path = bar._hoverPath
                bar._hoverPath = undefined
                bar._landed = true
                bar._landedPath = path
                bar.model.goTo(path)
                return
            }
            // Spring up: take the member out of the folder (now a loose top-level
            // item) and go up, keeping the drag alive. The parent grid's live
            // reorder then reflows/animates it under the cursor and fold-into-
            // another-folder works, just like any favourite drag. #18
            if (bar.editable && bar.model.currentPath)
                bar._takeOut()
            bar.model.goBack()
            if (bar._dragInside && bar.model.canGoBack) {
                bar._springArmed = true
                dwellTimer.restart()
            }
        }
    }

    // Drag onto the header, one area for all of it: a crumb under the drag
    // is told apart by where it is (_crumbAt), so the Back's dwell and a
    // crumb's never run at once. Only claims drag events, so the buttons
    // still get clicks.
    DropArea {
        anchors.fill: parent
        z: 1
        enabled: bar.dragSource !== null
        onEntered: drag => {
            // Only our own drags spring out of the folder; a file dragged
            // in from another program would otherwise leave the folder too
            // - and is not taken here, so the drop does not vanish on the
            // header.
            if (!bar.dragSource.isOwnDrag(drag)) {
                drag.accepted = false
                return
            }
            bar._dragInside = true
            bar._hoverAt(bar._crumbAt(drag.x, drag.y))
        }
        onPositionChanged: drag => {
            if (bar._dragInside)
                bar._hoverAt(bar._crumbAt(drag.x, drag.y))
        }
        onExited: {
            bar._dragInside = false
            bar._springArmed = false
            bar._hoverPath = undefined
            bar._landed = false
            dwellTimer.stop()
        }
        onDropped: drag => {
            dwellTimer.stop()
            bar._dragInside = false
            bar._springArmed = false
            bar._hoverPath = undefined
            bar._landed = false
            if (!bar.dragSource || !bar.dragSource.isOwnDrag(drag))
                return
            // On a crumb: to that level. Elsewhere, a direct drop (no
            // dwell) takes the member out of the folder.
            const path = bar._crumbAt(drag.x, drag.y)
            if (path !== undefined) {
                if (bar._dropOnLevel(path))
                    drag.accept(Qt.MoveAction)
            } else if (bar.editable) {
                bar._takeOut()
            }
        }
    }

    // One level above the open folder: its crumb and the arrow after it.
    component Crumb: RowLayout {
        id: crumb
        // The header it is a crumb of.
        required property var header
        required property var modelData
        required property int index
        readonly property string path: modelData.path
        readonly property alias button: crumbButton
        spacing: Kirigami.Units.smallSpacing

        PlasmaComponents.ToolButton {
            id: crumbButton
            // A click leaves the focus where it was, so typing still
            // searches.
            focusPolicy: Qt.TabFocus
            objectName: "crumb" + crumb.index
            readonly property string name: crumb.modelData.name
            Layout.maximumWidth: Kirigami.Units.gridUnit * 8
            // The folder names are the menu's or the user's: never
            // markup, nor a mnemonic - an "&" is a character.
            text: name.replace(/&/g, "&&")
            Kirigami.MnemonicData.enabled: false
            onClicked: {
                crumb.header.levelClicked()
                crumb.header.model.goTo(crumb.path)
            }
            contentItem: PlasmaComponents.Label {
                text: crumbButton.name
                textFormat: Text.PlainText
                elide: Text.ElideRight
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
            }
            Accessible.name: name

            // A drag held on it (the header's dwell).
            Rectangle {
                anchors.fill: parent
                radius: Kirigami.Units.cornerRadius
                color: ThemeColors.tint(Kirigami.Theme.highlightColor, 0.35)
                opacity: crumb.header._hoverPath === crumb.path ? 1 : 0
                FadeBehavior on opacity {}
            }
        }
        Kirigami.Icon {
            implicitWidth: Kirigami.Units.iconSizes.small
            implicitHeight: implicitWidth
            objectName: "crumbArrow"
            // On to the deeper level, which way the row runs: right to left
            // in a right-to-left layout (as Kirigami's breadcrumbs).
            source: LayoutMirroring.enabled ? "go-next-symbolic-rtl" : "go-next-symbolic"
            opacity: Const.SECONDARY_TEXT_OPACITY
        }
    }

    RowLayout {
        id: row
        anchors.fill: parent
        spacing: Kirigami.Units.smallSpacing

        PlasmaComponents.ToolButton {
            objectName: "drillBack"
            // A click leaves the focus where it was, so typing still
            // searches.
            focusPolicy: Qt.TabFocus
            // Back the way the row came, as Kirigami's own Back.
            icon.name: LayoutMirroring.enabled ? "go-previous-symbolic-rtl" : "go-previous-symbolic"
            text: i18nd("dev.xarbit.appgrid", "Back")
            onClicked: {
                bar.levelClicked()
                if (bar.model)
                    bar.model.goBack()
            }
        }

        // The levels between the top one (Back, and the tab's own) and the
        // open folder: crumbs to go to, and to drop on.
        Repeater {
            id: crumbs
            model: bar.model && bar.model.trail ? bar.model.trail : []
            delegate: Crumb { header: bar }
        }

        PlasmaComponents.Label {
            objectName: "drillName"
            Layout.fillWidth: true
            Layout.minimumWidth: Kirigami.Units.gridUnit * 3
            text: bar.model ? bar.model.currentFolderName : ""
            textFormat: Text.PlainText // a menu folder's caption
            font.bold: true
            elide: Text.ElideRight
        }
    }
}
