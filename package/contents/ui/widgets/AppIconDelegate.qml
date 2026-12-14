/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Reusable app icon delegate with configurable hover animation.
*/

pragma ComponentBehavior: Bound

import QtQuick
import "../js/fileurl.js" as FileUrl
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.components as PlasmaComponents

import "../controllers"
import "../js/constants.js" as Const
import "../js/richtext.js" as RichText

Item {
    id: root

    property string appName: ""
    // var, not string: a favorite with no entry in our app model (a System
    // Settings module) falls back to the KAStats QIcon (model.decoration).
    property var appIcon: Const.DEFAULT_ICON
    property string appGenericName: ""
    property string appComment: ""
    property string installSource: ""
    // How the cell draws (CellStyle).
    required property CellStyle cellStyle
    property bool isNew: false
    property bool hideLabel: false
    // Bumped by the model on a system icon-theme change so the icon re-renders
    // in place (a same-named icon won't reload otherwise). See ShadowedIcon.
    property int iconGeneration: 0
    // Identity used by the favorites drag controller. Set externally;
    // empty disables dragging when desktopFile is also empty.
    property string storageId: ""
    // Absolute path to the .desktop file for this app. Used to advertise
    // a text/uri-list MIME entry so external targets (taskbar, panel,
    // Dolphin, desktop) accept the dropped app.
    property string desktopFile: ""
    // Shared DragSource that carries the grab image and mime data while this
    // delegate is being dragged. Same pattern as Kickoff's `dragSource` (see
    // BUG 449426). When null, dragging is disabled entirely.
    property DragSource dragSource: null

    // -- Multi-select visuals --
    // Set by the owning GridView when this delegate's storageId is in the
    // selection set. Drives the accent halo + checkmark badge below.
    property bool selected: false
    // True when this delegate is the current selection anchor (last toggle).
    // A subtle dotted ring distinguishes it from plain selected items so
    // the user knows where Shift+click / Shift+Arrow will pivot from.
    property bool selectionAnchor: false

    // Parallel lists of storageIds and file:// URLs for the active multi-
    // selection. Populated by the owning GridView only when `selected` is
    // true so each delegate carries the bundle it would advertise if a
    // drag started here. Empty/length-1 falls back to single-item drag.
    property list<string> multiSelectionSids: []
    property list<string> multiSelectionUrls: []
    // Icon names parallel to multiSelectionSids — DragSource uses these to
    // render the stacked drag-preview pixmap for multi-item drags.
    property list<string> multiSelectionIcons: []
    signal clicked(var mouse)

    // Visual icon override for shuffle animation (set externally by the grid)
    property string displayIcon: ""

    // Emitted when shuffle animation wants to swap with another icon
    signal shuffleRequested()

    function shake() {
        playAnimation()
    }

    function playAnimation() {
        if (Kirigami.Units.longDuration === 0) return
        if (root.cellStyle.hoverAnimation === Const.HoverAnimation.Shuffle) {
            shuffleRequested()
        } else {
            cellIcon.play()
        }
    }

    // The pointer arrived: the hover animation (Grow follows the hover
    // itself), or a shuffle.
    function _hoverEntered() {
        if (Kirigami.Units.longDuration === 0) return
        if (root.cellStyle.hoverAnimation === Const.HoverAnimation.Shuffle)
            shuffleRequested()
        else
            cellIcon.hoverEntered()
    }

    // One-shot bounce acknowledging a Ctrl+D favourite toggle (#193). Dedicated
    // (not the configurable hover animation), so it plays whatever that's set to.
    function bounceFeedback() {
        cellIcon.bounce()
    }

    // The drag, selection and fold cues below are only ever shown on a few
    // cells at a time, so each is loaded on demand instead of being built (and
    // its colour bindings evaluated) in every cell of the grid.

    // Highlight background shown while this delegate is being dragged.
    Loader {
        anchors.fill: parent
        anchors.margins: Kirigami.Units.smallSpacing
        active: gestures.dragging
        sourceComponent: Rectangle {
            radius: Kirigami.Units.cornerRadius
            color: Kirigami.Theme.highlightColor
            opacity: 0.25
        }
    }

    // Hover / keyboard-current highlight. Mouse hover is gated by
    // hoverHighlight; keyboard navigation always shows it so the current item
    // stays visible. A selected cell shows the selection halo instead. Both
    // sit below the content so the icon and label stay legible.
    CellHighlight {
        kind: CellHighlight.Hover
        shown: root.cellStyle.hoverHighlight && root._hovered
               && !root.selected && !gestures.dragging
    }
    CellHighlight {
        kind: root.selectionAnchor ? CellHighlight.Anchor : CellHighlight.Selected
        shown: root.selected && !gestures.dragging
    }
    // Another favourite is hovering this cell's centre long enough to merge
    // into a folder (#18).
    readonly property bool _isFoldTarget: !!root.dragSource && root.dragSource.isFoldTargetApp(root.storageId)
    CellHighlight {
        kind: CellHighlight.FoldTarget
        shown: root._isFoldTarget
    }

    // The app icon's rect in this delegate's coordinates — the fold target zone
    // for drag-to-folder (#200): dropping a favourite onto the icon merges, the
    // rest of the cell reorders.
    readonly property rect iconRect: Qt.rect(contentLayout.x + iconCell.x,
                                             contentLayout.y + iconCell.y,
                                             iconCell.width, iconCell.height)

    // Icon + label, sized to its content and centred vertically in the cell.
    // The cell height budget (gridmetrics) is slightly taller than two text
    // lines; centring splits that slack evenly top/bottom instead of pooling
    // it under the label, which tightens the visual row spacing (Kickoff).
    ColumnLayout {
        id: contentLayout
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.leftMargin: Kirigami.Units.smallSpacing
        anchors.rightMargin: Kirigami.Units.smallSpacing
        spacing: Kirigami.Units.smallSpacing

        Item {
            id: iconCell
            Layout.alignment: Qt.AlignHCenter
            implicitWidth: root.cellStyle.iconSize
            implicitHeight: root.cellStyle.iconSize

            // True while this cell is part of the favorites drag being held over
            // the launcher's delete area — its icon yields to a ✕ remove marker,
            // Kickoff-style, reverting the moment the cursor returns to the grid
            // or leaves the window (#193). For a multi-drag every selected cell
            // is marked (its storageId is in the drag's sid list), not just the
            // one the drag started from.
            readonly property bool _showRemoveMarker: root.dragSource
                && root.dragSource.dropWillRemove
                && root.dragSource.isSourceApp(root, root.storageId)

            AppIcon {
                id: cellIcon
                anchors.fill: parent
                source: root.displayIcon || root.appIcon || Const.DEFAULT_ICON
                reloadToken: root.iconGeneration
                shadowEnabled: root.cellStyle.shadowEnabled
                hoverAnimation: root.cellStyle.hoverAnimation
                hovered: root._hovered
                marker: root._isFoldTarget ? AppIcon.Marker.FoldTarget
                      : parent._showRemoveMarker ? AppIcon.Marker.Remove : AppIcon.Marker.None
            }

            // "New" badge — Plasma's standard pill (Kirigami.Badge). Behind a
            // Loader so it is only created for icons that are actually new.
            Loader {
                id: newBadgeLoader
                active: root.isNew
                asynchronous: true
                source: "NewAppBadge.qml"
                // Flush inside the icon's top-right corner — not overhanging,
                // which the view's clip would cut off on the top row, making the
                // badge look like it jumps position between rows.
                anchors.top: parent.top
                anchors.right: parent.right
                z: 1
                // Scale the badge with the size preset, but steeper than the
                // labels (fontScale squared): Large stays full size, Medium and
                // Small shrink more so the pill never crowds a small icon.
                onLoaded: (item as NewAppBadge).fontScale = Qt.binding(() => root.cellStyle.fontScale * root.cellStyle.fontScale)
            }

        }

        PlasmaComponents.Label {
            Layout.fillWidth: true
            // Always reserve two lines so every delegate is the same height
            // and icons stay row-aligned whether a name is one or two lines
            // (Kickoff KickoffGridDelegate).
            Layout.preferredHeight: lineCount === 1 ? implicitHeight * 2 : implicitHeight
            visible: !root.hideLabel
            verticalAlignment: Text.AlignTop
            // The name comes from a desktop entry any app can install: never markup.
            textFormat: Text.PlainText
            text: root.appName
            font.pointSize: Kirigami.Theme.defaultFont.pointSize * root.cellStyle.fontScale
            elide: Text.ElideRight
            maximumLineCount: 2
            wrapMode: Text.Wrap
            horizontalAlignment: Text.AlignHCenter
        }
    }

    // Tooltip (app name, description, install source) — built lazily on hover
    // rather than eagerly per delegate at grid build.
    // The install source is a key ("System", "Web App"; C++ InstallSource):
    // shown translated. Flatpak, Snap and AppImage are names (review
    // 2026-12-13, A5-DS).
    function _sourceLabel(source) {
        return source === "System" ? i18ndc("dev.xarbit.appgrid", "@info where an app was installed from", "System")
             : source === "Web App" ? i18ndc("dev.xarbit.appgrid", "@info where an app was installed from", "Web App")
             : source
    }

    function _tooltipText() {
        var parts = []
        if (root.appName)
            parts.push(root.appName)
        if (root.appComment)
            parts.push(root.appComment)
        else if (root.appGenericName && root.appGenericName !== root.appName)
            parts.push(root.appGenericName)
        if (root.installSource.length > 0)
            parts.push(i18nd("dev.xarbit.appgrid", "Source: %1", _sourceLabel(root.installSource)))
        // The attached tooltip is one shared AutoText label: escape the parts
        // (they come from the desktop entry) so they render as written.
        return RichText.plainAsRich(parts.join("\n"))
    }

    PlasmaComponents.ToolTip.text: (root.cellStyle.showTooltips && root._hovered) ? root._tooltipText() : ""
    PlasmaComponents.ToolTip.visible: root.cellStyle.showTooltips && root._hovered
    PlasmaComponents.ToolTip.delay: Kirigami.Units.toolTipDelay

    // On the tile, not its MouseArea (an inset child an assistive tool
    // treats as a separate, unnamed object); a press from one launches it
    // like a click (review 2026-12-14, F21-DS). Whole sentences, so a
    // translator orders and punctuates them (review 2026-12-13, F27-DS).
    Accessible.name: root.isNew && root.selected
        ? i18ndc("dev.xarbit.appgrid", "@info accessible name of an app tile; %1 is the app's name", "%1, new, selected", root.appName)
        : root.isNew ? i18ndc("dev.xarbit.appgrid", "@info accessible name of an app tile; %1 is the app's name", "%1, new", root.appName)
        : root.selected ? i18ndc("dev.xarbit.appgrid", "@info accessible name of an app tile; %1 is the app's name", "%1, selected", root.appName)
        : root.appName
    Accessible.role: Accessible.Button
    Accessible.description: root.appGenericName
    Accessible.focusable: true
    Accessible.onPressAction: root.clicked({ button: Qt.LeftButton, modifiers: Qt.NoModifier, x: 0, y: 0 })

    MouseArea {
        id: delegateMouse
        // Match the highlight inset (above) rather than filling the whole cell, so
        // hover/select only react over the visible highlight and the gap between
        // tiles is neutral — a clearer target for drop-between reordering (#200).
        anchors.fill: parent
        anchors.margins: Kirigami.Units.smallSpacing
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        cursorShape: gestures.dragging ? Qt.ClosedHandCursor : Qt.PointingHandCursor

        onEntered: if (!Kirigami.Settings.hasTransientTouchInput) root._hoverEntered()

        onClicked: function(mouse) {
            root.clicked(mouse)
        }

        // A long press with a mouse, touchpad or stylus opens the menu; on a
        // touchscreen the long press picks the icon up (CellGestures), and
        // the menu comes on release. Told apart by whether a finger is on the
        // cell, not by the event's source: Qt hands pressAndHold a
        // synthesized source for every device, so that test let no long
        // press through at all.
        onPressAndHold: function(mouse) {
            if (!gestures.touching)
                root.clicked({ button: Qt.RightButton, x: mouse.x, y: mouse.y })
        }

    }

    // QUrl typed property for the .desktop file. The Drag.mimeData array form
    // of text/uri-list requires QUrl values (not strings), so we bind once
    // here so QML does the string → url conversion at the property boundary.
    readonly property url desktopFileUrl: root.desktopFile.length > 0
        ? FileUrl.toFileUrl(root.desktopFile) : ""

    // -- Drag handler for favorites reordering and external drag-out --
    // A DragHandler on this delegate activates the shared DragSource (see
    // appgrid.dragSource / DragSource.qml). Internal reorder identifies "our"
    // drags via dragSource.isOwnDrag(drag) and reads dragSource.sourceItem
    // (set to this delegate). External drop targets receive `text/uri-list`
    // pointing at the app's .desktop file.
    function _beginDrag(handler: DragHandler) {
        if (!root.dragSource) return
        if (!handler.active) {
            root.dragSource.endDrag()
            return
        }
        // Multi-drag activates only when this delegate is part of a 2+ item
        // selection. DragSource caches the sid list so internal reorder can
        // opt out; external targets (Plasma panel, Dolphin) consume the
        // multi-entry text/uri-list directly.
        // Multi-drag is decided by the selection's storageIds, not its URLs:
        // internal reorder/fold needs the sids, and some favourites (System
        // Settings modules) have no .desktop URL to advertise.
        const isMulti = root.selected && root.multiSelectionSids.length > 1
        let mime = {}
        if (isMulti && root.multiSelectionUrls.length > 1) {
            // Newline-joined wire format per RFC 2483. The single-item
            // path below relies on a `property url` for QString → QUrl
            // coercion at the property boundary; that trick doesn't work
            // for a JS array (Qt won't bulk-coerce its elements), so we
            // pass the RFC text form instead — QMimeData parses it into
            // QList<QUrl> on the drop side.
            mime["text/uri-list"] = root.multiSelectionUrls.join("\r\n")
        } else if (root.desktopFileUrl.toString().length > 0) {
            mime["text/uri-list"] = [root.desktopFileUrl]
        }
        const sids = isMulti ? root.multiSelectionSids : []
        const icons = isMulti ? root.multiSelectionIcons : []
        root.dragSource.beginDrag(root, cellIcon, mime, handler, sids, icons)
    }

    // Drags: past a threshold with a mouse, after a long press on touch, so
    // a swipe scrolls the grid instead of moving an icon.
    CellGestures {
        id: gestures
        dragEnabled: root.dragSource !== null
                     && (root.storageId.length > 0 || root.desktopFile.length > 0)
        onDragChanged: handler => root._beginDrag(handler)
        onMenuRequested: position => root.clicked({ button: Qt.RightButton, x: position.x, y: position.y })
    }

    // A pointer over the cell. Not while the user is touching: a finger
    // leaves no hover to end, so highlight, tooltip and the hover animation
    // would stay on the last cell touched.
    readonly property bool _hovered: delegateMouse.containsMouse && !Kirigami.Settings.hasTransientTouchInput

    // Picked up by a long press on touch: a bounce says so.
    Connections {
        target: gestures
        function onPickedUpChanged() {
            if (gestures.pickedUp)
                cellIcon.bounce()
        }
    }

    // An icon of this cell is being dragged.
    readonly property bool dragging: gestures.dragging

    // Lift delegate above siblings while dragging
    z: dragging ? 10 : 0
}
