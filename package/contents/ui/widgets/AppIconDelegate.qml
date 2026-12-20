/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    An app cell: the app's icon (with its hover animation, a "new" badge, the
    drag and fold cues) and name - a GridCell, as the folder tiles
    (FolderCell) are, so both answer the pointer, the gestures and the
    keyboard alike. Clicks come out as clicked(mouse): a right click, a long
    press and a touch pick-up released all with Qt.RightButton.
*/

pragma ComponentBehavior: Bound

import QtQuick

import "../js/constants.js" as Const
import "../js/fileurl.js" as FileUrl
import "../js/richtext.js" as RichText
import "../js/installsource.js" as InstallSource

GridCell {
    id: root

    property string appName: ""
    // var, not string: a favorite with no entry in our app model (a System
    // Settings module) falls back to the KAStats QIcon (model.decoration).
    property var appIcon: Const.DEFAULT_ICON
    property string appGenericName: ""
    property string appComment: ""
    property string installSource: ""
    property bool isNew: false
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
    // The menu path the app is shown under, where its view knows one (the
    // category sections' section or sub-section); undefined elsewhere. A
    // drag carries it (DragSource.sourceMenuScope).
    property var menuScope: undefined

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

    // The icon the Shuffle put here instead of the app's own (IconShuffle);
    // dropped when the cell is given another app (a reused delegate, a
    // changed row).
    property var displayIcon: ""
    onAppIconChanged: displayIcon = ""
    onStorageIdChanged: displayIcon = ""
    Component.onCompleted: root.cellStyle.shuffle.register(root)
    Component.onDestruction: root.cellStyle.shuffle.unregister(root)
    // The shake on open, for every grid at once.
    Connections {
        target: root.cellStyle
        function onShakeAll() {
            if (root.visible)
                root.shake()
        }
    }

    label: root.appName
    dragEnabled: root.dragSource !== null && (root.storageId.length > 0 || root.desktopFile.length > 0)
    // Another favourite is hovering this cell's centre long enough to merge
    // into a folder (#18).
    foldTarget: !!root.dragSource && root.dragSource.isFoldTargetApp(root.storageId)
    // Whole sentences, so a translator orders and punctuates them (review
    // 2026-12-13, F27-DS).
    accessibleName: root.isNew && root.selected
        ? i18ndc("dev.xarbit.appgrid", "@info accessible name of an app tile; %1 is the app's name", "%1, new, selected", root.appName)
        : root.isNew ? i18ndc("dev.xarbit.appgrid", "@info accessible name of an app tile; %1 is the app's name", "%1, new", root.appName)
        : root.selected ? i18ndc("dev.xarbit.appgrid", "@info accessible name of an app tile; %1 is the app's name", "%1, selected", root.appName)
        : root.appName
    accessibleDescription: root.appGenericName
    // Built only while it shows, not eagerly per cell at grid build.
    toolTipShown: root.cellStyle.showTooltips && root.hovered
    toolTipText: root.toolTipShown ? root._tooltipText() : ""

    onActivated: mouse => root.clicked(mouse)
    onMenuRequested: (x, y) => root.clicked({ button: Qt.RightButton, x: x, y: y })
    onHoverEntered: root._hoverEntered()
    // Picked up by a long press on touch: a bounce says so.
    onPickedUpChanged: if (root.pickedUp) cellIcon.bounce()
    onDragChanged: handler => root._beginDrag(handler)

    // The configured moment, once (the shake on open): IconMotion chooses.
    function shake() {
        cellIcon.play()
    }

    // The pointer arrived: the hover animation (Grow follows the hover
    // itself).
    function _hoverEntered() {
        cellIcon.hoverEntered()
    }

    // One-shot bounce acknowledging a Ctrl+D favourite toggle (#193). Dedicated
    // (not the configurable hover animation), so it plays whatever that's set to.
    function bounceFeedback() {
        cellIcon.bounce()
    }

    // Tooltip: the app's name, description and install source (a key,
    // shown through js/installsource.js).
    readonly property var _t: ({ i18ndc: i18ndc })

    function _tooltipText() {
        var parts = []
        if (root.appName)
            parts.push(root.appName)
        if (root.appComment)
            parts.push(root.appComment)
        else if (root.appGenericName && root.appGenericName !== root.appName)
            parts.push(root.appGenericName)
        if (root.installSource.length > 0)
            parts.push(i18nd("dev.xarbit.appgrid", "Source: %1", InstallSource.label(root.installSource, root._t)))
        // The attached tooltip is one shared AutoText label: escape the parts
        // (they come from the desktop entry) so they render as written.
        return RichText.plainAsRich(parts.join("\n"))
    }

    // QUrl typed property for the .desktop file. The Drag.mimeData array form
    // of text/uri-list requires QUrl values (not strings), so we bind once
    // here so QML does the string → url conversion at the property boundary.
    readonly property url desktopFileUrl: root.desktopFile.length > 0
        ? FileUrl.toFileUrl(root.desktopFile) : ""

    // -- Drag for favorites reordering and external drag-out --
    // The shared DragSource carries the drag (see appgrid.dragSource /
    // DragSource.qml). Internal reorder identifies "our" drags via
    // dragSource.isOwnDrag(drag) and reads dragSource.sourceItem (set to this
    // delegate). External drop targets receive `text/uri-list` pointing at
    // the app's .desktop file.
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

    // True while this cell is part of the favorites drag being held over the
    // launcher's delete area — its icon yields to a ✕ remove marker,
    // Kickoff-style, reverting the moment the cursor returns to the grid or
    // leaves the window (#193). For a multi-drag every selected cell is
    // marked (its storageId is in the drag's sid list), not just the one the
    // drag started from.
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
        ownSpeed: root.cellStyle.iconsOwnSpeed
        hovered: root.hovered
        // The panel's one Shuffle swaps this cell's icon with another's.
        onShuffleRequested: root.cellStyle.shuffle.shuffle(root)
        marker: root.foldTarget ? AppIcon.Marker.FoldTarget
              : root._showRemoveMarker ? AppIcon.Marker.Remove : AppIcon.Marker.None
    }

    // "New" badge — Plasma's standard pill (Kirigami.Badge). Behind a Loader
    // so it is only created for icons that are actually new. Flush inside the
    // icon's top-right corner — not overhanging, which the view's clip would
    // cut off on the top row, making the badge look like it jumps position
    // between rows.
    Loader {
        id: newBadgeLoader
        active: root.isNew
        asynchronous: true
        source: "NewAppBadge.qml"
        anchors.top: parent.top
        anchors.right: parent.right
        z: 1
        // Scale the badge with the size preset, but steeper than the labels
        // (fontScale squared): Large stays full size, Medium and Small shrink
        // more so the pill never crowds a small icon.
        onLoaded: (item as NewAppBadge).fontScale = Qt.binding(() => root.cellStyle.fontScale * root.cellStyle.fontScale)
    }
}
