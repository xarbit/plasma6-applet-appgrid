/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Unified search results list — renders app results and KRunner results
    in a single ListView with continuous keyboard navigation. Sections are
    grouped under Kirigami.ListSectionHeader with per-section counts; the
    list shows a centered icon + label when a search returns nothing.
*/

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.components as PlasmaComponents
import org.kde.plasma.extras as PlasmaExtras
import dev.xarbit.appgrid.models

import "../controllers"
import "../widgets"
import "../js/themecolors.js" as ThemeColors
import "../js/constants.js" as Const
import "../js/favoriteid.js" as FavoriteId
import "../js/searchtext.js" as SearchText
import "../js/installsource.js" as InstallSource
import "../js/fileurl.js" as FileUrl

ListView {
    id: listView
    // For js/installsource.js, which has no i18n of its own.
    readonly property var _t: ({ i18ndc: i18ndc })
    // A list for a screen reader, as the grids are (review 2026-12-14, F13-GLM).
    Accessible.role: Accessible.List
    Accessible.name: i18nd("dev.xarbit.appgrid", "Search results")
    // Touch flick tuning shared with the app grids (#234).
    maximumFlickVelocity: Const.FLICK_MAX_VELOCITY
    flickDeceleration: Const.FLICK_DECELERATION

    property PlasmaComponents.TextField searchField: null
    // How the rows draw (CellStyle). Its label scale applies to the result
    // name only: the subtext sticks to Kirigami.Theme.smallFont, which would
    // shrink too far below it.
    required property CellStyle cellStyle
    PlasmaComponents.ScrollBar.vertical: OverlayScrollBar { showScrollbars: listView.cellStyle.showScrollbars }
    // Show the Alt+N launch-shortcut badge on each row. The shortcut still
    // works when hidden — this only drops the visual label (#165).
    property bool showShortcuts: true
    // Each result's icon, and its buttons: the star and the menu, which stay
    // there by right click and by key.
    property bool showIcons: true
    property bool showActions: true
    // KRunner is still matching the query: "No results" waits for it.
    property bool runnersBusy: false

    // Favourite toggle on the highlighted row (#200). The manager owns the
    // mutation + folder cleanup; the bridge resolves a runner row's favourite id
    // (the menu uses the same two). Left null disables the star button.
    property var favoritesManager: null
    property var plasmoidBridge: null
    // The launcher's shared DragSource: an app row drags out to a panel,
    // the desktop or a file manager, as a tile does. Null: no drag.
    property var dragSource: null
    // Bumped on any favourites change so the star's filled/outline state and the
    // per-row "is favourite" binding re-evaluate (isFavorite() isn't a property).
    property int _favRevision: 0
    Connections {
        target: listView.favoritesManager ? listView.favoritesManager.sharedFavoritesModel : null
        ignoreUnknownSignals: true
        function onCountChanged() { listView._favRevision++ }
    }

    signal launched(int index)
    signal contextMenuRequested(int index, string storageId, string desktopFile)
    signal runnerContextMenuRequested(int index)

    clip: true
    reuseItems: true

    // The selection is held in one place, SearchSelection: the list shows
    // it and never moves it itself - its own key handling is off, and every
    // move of the user goes through choose() (review 2026-12-14 second
    // round, R1-DS (F1): the list worked the rules out from its count
    // changes, polish order and the index it kept, QA2 and QA12).
    currentIndex: selection.currentRow
    readonly property alias selectedRow: selection.currentRow
    keyNavigationEnabled: false
    SearchSelection {
        id: selection
        model: listView.model
        query: listView.searchField ? listView.searchField.text : ""
        // New results: from the top, however far the last ones were
        // scrolled. Under a resting cursor its first pointChanged anchors the
        // gate instead of claiming the highlight.
        onRestarted: {
            hoverGate.reset()
            listView.positionViewAtBeginning()
        }
        onQueryChanged: if (query.length === 0) hoverGate.reset()
    }

    // Keyboard nav animates the highlight; hover-driven selects snap so the
    // highlight tracks the cursor crisply across rows.
    property bool _suppressHighlightAnim: false
    readonly property var _clearSuppressHighlightAnim: function() {
        _suppressHighlightAnim = false
    }
    highlightMoveDuration: (cellStyle.animateHighlight && !_suppressHighlightAnim)
        ? Kirigami.Units.shortDuration : 0
    highlightResizeDuration: 0
    // One themed renderer per row, so hover and keyboard-focus never
    // stack visually (would otherwise reveal a corner mismatch).
    highlight: PlasmaExtras.Highlight {}

    // --- Hover-select gating ---
    // HoverGate decides whether a pointChanged event should claim the
    // highlight; see HoverGate.qml. Count snap re-establishes the top
    // match on every search-query change because a hover-set currentIndex
    // breaks the `count > 0 ? 0 : -1` binding.

    HoverGate { id: hoverGate; objectName: "hoverGate" }

    Kirigami.WheelHandler {
        target: listView
        onWheel: hoverGate.markWheel()
    }

    // The user selects @p row (keys, pointer, star): the selection follows
    // that result as the list rebuilds.
    function choose(row) {
        selection.choose(row)
    }

    function _tryHoverSelect(row, pointerY, idx, scenePos) {
        if (!hoverGate.allows(scenePos))
            return

        const top = row.mapToItem(listView, 0, 0).y
        const bottom = row.mapToItem(listView, 0, row.height).y
        const clipped = top < 0 || bottom > height
        const mouseYInList = row.mapToItem(listView, 0, pointerY).y
        const inBottomEdge = mouseYInList > height - Kirigami.Units.smallSpacing * 2

        if ((!clipped || !inBottomEdge) && currentIndex !== idx) {
            _suppressHighlightAnim = true
            choose(idx)
            Qt.callLater(_clearSuppressHighlightAnim)
        }
    }

    // The current result's two row actions, for the keyboard (review
    // 2026-12-13, F1-04: the star and the menu button were pointer-only).
    // The delegate is an inline component with no type name to cast to:
    // its members are read untyped.
    // qmllint disable missing-property
    function toggleCurrentFavorite() {
        const row = currentItem
        if (row && row.favoritable && favoritesManager) {
            // Starring is a choice: the selection follows the result as it
            // re-ranks (QA2), the top pick too.
            choose(currentIndex)
            favoritesManager.toggleFavorite(row.favoriteId)
        }
    }
    function openCurrentMenu() {
        const row = currentItem
        if (!row)
            return
        if (row.actsLikeApp)
            contextMenuRequested(row.model.index, row.model.storageId || "", row.model.desktopFile || "")
        else
            runnerContextMenuRequested(row.model.index)
    }
    // qmllint enable missing-property

    // PgDn lands on the partially-clipped bottom row so the user never
    // loses a result; if the bottom fits fully, step past it. PgUp goes
    // the symmetric distance back from the current top, so a PgDn/PgUp
    // pair returns to the previous viewport.
    function pageDown() {
        if (count === 0) return
        const { top, bottom } = _viewportEdges()
        const next = _rowExceedsViewport(bottom, true)
            ? bottom
            : Math.min(count - 1, bottom + 1)
        _navTo(next)
    }
    function pageUp() {
        if (count === 0) return
        const { top, bottom } = _viewportEdges()
        const next = _rowExceedsViewport(top, false)
            ? top
            : Math.max(0, top - Math.max(1, bottom - top))
        _navTo(next)
    }
    function goHome() {
        if (count === 0) return
        choose(0)
        positionViewAtBeginning()
    }
    // Back to the just-opened state: the top, the first result current.
    function resetView() {
        contentY = originY
        selection.selectTop()
    }
    function goEnd() {
        if (count === 0) return
        choose(count - 1)
        positionViewAtEnd()
    }

    // indexAt() returns -1 when the probe pixel is past the content,
    // which happens whenever the list is shorter than the viewport.
    // Clamp so navigation still works in that case.
    function _viewportEdges() {
        let top = indexAt(width / 2, contentY)
        let bottom = indexAt(width / 2, contentY + height - 1)
        if (top < 0) top = 0
        if (bottom < 0) bottom = count - 1
        return { top, bottom }
    }
    function _rowExceedsViewport(idx, atBottom) {
        const item = itemAtIndex(idx)
        if (!item) return false
        return atBottom
            ? item.y + item.height > contentY + height
            : item.y < contentY
    }
    function _navTo(idx) {
        if (idx === currentIndex) return
        choose(idx)
        positionViewAtIndex(idx, ListView.Beginning)
    }

    // The model names each row's section, labelled and safe to show
    // (UnifiedSearchModel::sectionLabel; review 2026-12-14 second round,
    // F17-DS: a private string protocol with it lived here).
    section.property: "section"
    section.criteria: ViewSection.FullString
    section.delegate: Kirigami.ListSectionHeader {
        required property string section
        width: listView.width
        text: section
    }

    // A row's action (the star, the menu): at rest the icon where the button
    // would show it, the button itself only once the pointer or the keyboard
    // is on the row - and kept then. A Plasma ToolButton on every row held its
    // frame, theme and tooltip: about 1.5 MB in twelve rows (docs/memory.md).
    // A finger, which has no hover, taps the icon.
    component RowAction: Item {
        id: rowAction
        required property string iconName
        required property string tip
        required property bool live
        signal triggered()
        property bool _made: live
        onLiveChanged: if (live) _made = true
        implicitWidth: buttonTemplate.implicitWidth
        implicitHeight: buttonTemplate.implicitHeight
        Accessible.role: Accessible.Button
        Accessible.name: tip
        Accessible.ignored: _made
        Accessible.onPressAction: triggered()

        Kirigami.Icon {
            anchors.centerIn: parent
            width: buttonTemplate.icon.width > 0 ? buttonTemplate.icon.width : Kirigami.Units.iconSizes.smallMedium
            height: width
            source: rowAction.iconName
            visible: !rowAction._made
            TapHandler {
                enabled: !rowAction._made
                onTapped: rowAction.triggered()
            }
        }
        Loader {
            objectName: "actionButton"
            anchors.fill: parent
            active: rowAction._made
            sourceComponent: PlasmaComponents.ToolButton {
                icon.name: rowAction.iconName
                PlasmaComponents.ToolTip.text: rowAction.tip
                Accessible.name: rowAction.tip
                PlasmaComponents.ToolTip.visible: hovered
                PlasmaComponents.ToolTip.delay: Kirigami.Units.toolTipDelay
                onClicked: rowAction.triggered()
            }
        }
    }
    // The size the actions' buttons have, for their icons at rest.
    PlasmaComponents.ToolButton {
        id: buttonTemplate
        visible: false
        icon.name: "overflow-menu"
    }

    // A small install-source tag (Flatpak/Snap/…). A plain themed pill, not
    // Kirigami.Chip: under the Kirigami 6.27 union style the Chip dropped the
    // labelItem alias (broke the view load), rendered oversized, and didn't
    // follow the dark theme. Built from Kirigami.Theme colours like the shortcut
    // badge so it stays compact and correct under every style.
    component InfoChip: Rectangle {
        property alias text: chipLabel.text
        implicitWidth: chipLabel.implicitWidth + Kirigami.Units.smallSpacing * 3
        implicitHeight: chipLabel.implicitHeight + Kirigami.Units.smallSpacing
        radius: Kirigami.Units.cornerRadius
        color: ThemeColors.tint(Kirigami.Theme.textColor, 0.08)
        border.width: 1
        border.color: ThemeColors.tint(Kirigami.Theme.textColor, 0.2)

        PlasmaComponents.Label {
            id: chipLabel
            textFormat: Text.PlainText // a runner's category / install source
            anchors.centerIn: parent
            font.pointSize: Kirigami.Theme.smallFont.pointSize
            opacity: Const.SECONDARY_TEXT_OPACITY
            elide: Text.ElideRight
        }
    }

    component ShortcutBadge: Rectangle {
        property int number: 0
        property bool shown: true
        visible: number > 0 && shown
        implicitWidth: badgeLabel.implicitWidth + Kirigami.Units.smallSpacing * 2
        implicitHeight: Kirigami.Units.gridUnit * 1.5
        radius: Kirigami.Units.cornerRadius
        color: ThemeColors.tint(Kirigami.Theme.highlightColor, 0.15)
        border.width: 1
        border.color: ThemeColors.tint(Kirigami.Theme.textColor, 0.2)
        Accessible.ignored: true

        PlasmaComponents.Label {
            id: badgeLabel
            anchors.centerIn: parent
            text: i18ndc("dev.xarbit.appgrid", "@label keyboard shortcut; %1 is a digit", "Alt+%1", parent.number)
            font.bold: true
            font.pointSize: Kirigami.Theme.smallFont.pointSize
            opacity: Const.SECONDARY_TEXT_OPACITY
        }
    }

    EmptyStateMessage {
        objectName: "noResults"
        anchors.centerIn: parent
        width: parent.width - Kirigami.Units.gridUnit * 4
        // Not while the runners still match: a slow runner's results came in
        // under a "No results" already shown (review 2026-12-14, F11-GLM).
        readonly property string query: listView.searchField ? SearchText.normalized(listView.searchField.text) : ""
        visible: listView.count === 0 && !listView.runnersBusy && query.length > 0
        iconSource: "system-search-symbolic"
        text: query.length > 0 ? i18nd("dev.xarbit.appgrid", "No results for \"%1\"", query) : ""
    }

    delegate: PlasmaComponents.ItemDelegate {
        id: resultDelegate
        required property var model
        width: listView.width
        height: Math.max(listView.showIcons ? listView.cellStyle.iconSize : 0, contentItem.implicitHeight) + Kirigami.Units.smallSpacing * 2
        leftPadding: Kirigami.Units.largeSpacing
        rightPadding: Kirigami.Units.largeSpacing
        highlighted: listView.currentIndex === resultDelegate.model.index
        // PlasmaExtras.Highlight on the ListView draws all row backgrounds.
        background: null
        // text stays at textColor on selection (the
        // PlasmaExtras.Highlight tint is translucent, not an opaque
        // highlightColor fill), only press flips to highlightedTextColor.
        readonly property color labelColor: down
            ? Kirigami.Theme.highlightedTextColor
            : Kirigami.Theme.textColor

        // Whole messages, each with its placeholders, so a translation can
        // order them; no fragments glued with ": " and ", " (review
        // 2026-12-14, F16-DS).
        readonly property string _a11yName: resultDelegate.itemHidden
            ? i18ndc("dev.xarbit.appgrid", "@info:accessible %1 is a search result that is a hidden app", "%1 (hidden)", resultDelegate.model.name || "")
            : (resultDelegate.model.name || "")
        Accessible.name: resultDelegate.model.shortcutNumber > 0
            ? i18ndc("dev.xarbit.appgrid", "@info:accessible %1 is the digit of its Alt shortcut, %2 the search result", "Alt+%1: %2",
                     resultDelegate.model.shortcutNumber, resultDelegate._a11yName)
            : resultDelegate._a11yName
        Accessible.role: Accessible.Button
        Accessible.description: resultDelegate.model.subtext || ""
        Accessible.focusable: true

        // The row is filled anew as results come: a click counts for the
        // result it was pressed on. Clicked without a press (a screen
        // reader's action), it is the one there.
        property string _pressedKey: ""
        onPressed: _pressedKey = selection.keyAt(resultDelegate.model.index)
        onCanceled: _pressedKey = ""
        onClicked: {
            const pressed = _pressedKey
            _pressedKey = ""
            if (pressed === "" || pressed === selection.keyAt(resultDelegate.model.index))
                listView.launched(resultDelegate.model.index)
        }

        // Runner rows that resolve to a .desktop file (KRunner's services
        // runner returns installed apps as runner rows) get the same
        // App context menu as native app rows — they ARE apps, just
        // surfaced through a different model lane.
        // A jump-list action row resolves the parent app's storage id, but it must
        // route to the runner menu so the ACTION (not the plain app) is favourited.
        readonly property bool actsLikeApp: (resultDelegate.model.resultType === "app"
                                             || (resultDelegate.model.storageId || "").length > 0)
                                            && resultDelegate.model.isRunnerAction !== true

        // The pointer or the keyboard is on this row: its actions are buttons.
        readonly property bool inReach: rowHover.hovered || highlighted
        // Hidden apps surface in results only with "show hidden in search" on;
        // flag them so the row dims and shows the hidden indicator below.
        readonly property bool itemHidden: resultDelegate.model.isHidden === true

        // Favourite id for the star button. App-like rows favourite by storage id
        // (same as showForApp); other runner rows ask the bridge (same as
        // showForRunner). Empty = not favouritable. Only visible (virtualized) rows
        // render, so the bridge lookup runs for a handful of rows, not the list.
        readonly property string favoriteId: {
            if (actsLikeApp)
                return (resultDelegate.model.storageId || "").length > 0 ? FavoriteId.toPrefixed(resultDelegate.model.storageId) : ""
            return listView.plasmoidBridge ? listView.plasmoidBridge.runner.favoriteId(resultDelegate.model.sourceIndex) : ""
        }
        // Not with the favourites switched off (no manager): no star.
        readonly property bool favoritable: favoriteId.length > 0 && !!listView.favoritesManager
        readonly property bool isFavorite: {
            void listView._favRevision // re-evaluate when favourites change
            return favoritable && listView.favoritesManager
                   && listView.favoritesManager.isFavorite(favoriteId)
        }

        TapHandler {
            acceptedButtons: Qt.RightButton
            // A finger has no buttons: without this a tap on a result was the
            // menu's too (review 2026-12-14, found with the tile parity tests).
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad | PointerDevice.Stylus
            onTapped: {
                if (resultDelegate.actsLikeApp) {
                    listView.contextMenuRequested(resultDelegate.model.index,
                                                  resultDelegate.model.storageId || "",
                                                  resultDelegate.model.desktopFile || "")
                } else {
                    listView.runnerContextMenuRequested(resultDelegate.model.index)
                }
            }
        }

        // An app row drags its .desktop file out (text/uri-list), as a tile
        // does; by mouse only: a finger on the list scrolls it.
        readonly property url desktopFileUrl: (resultDelegate.model.desktopFile || "").length > 0
            ? FileUrl.toFileUrl(resultDelegate.model.desktopFile) : ""
        DragHandler {
            id: rowDrag
            objectName: "resultDrag"
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad | PointerDevice.Stylus
            enabled: !!listView.dragSource && resultDelegate.desktopFileUrl.toString().length > 0
            target: null
            // As the tiles' (CellGestures): no drag from a jittery touchpad.
            dragThreshold: 16
            onActiveChanged: {
                if (active)
                    listView.dragSource.beginDrag(resultDelegate, listView.showIcons ? resultIcon : resultDelegate,
                                                  { "text/uri-list": [resultDelegate.desktopFileUrl] }, rowDrag)
                else
                    listView.dragSource.endDrag()
            }
        }

        HoverHandler {
            id: rowHover
            // pointChanged also catches cursor motion within the row, so
            // the select retries once the list-change gate releases —
            // hoveredChanged alone wouldn't re-fire in that case.
            onPointChanged: if (hovered)
                listView._tryHoverSelect(resultDelegate, point.position.y,
                                         resultDelegate.model.index, point.scenePosition)
        }

        // A hidden app: its icon dimmed and its name as secondary text, beside
        // the indicator - the whole row dimmed, and its subtext again on top,
        // was too faint to read (review 2026-12-27, Z2-DS).
        contentItem: RowLayout {
            spacing: Kirigami.Units.largeSpacing

            ShortcutBadge {
                number: resultDelegate.model.shortcutNumber
                shown: listView.showShortcuts
            }

            ShadowedIcon {
                id: resultIcon
                objectName: "resultIcon"
                visible: listView.showIcons
                implicitWidth: listView.cellStyle.iconSize
                implicitHeight: listView.cellStyle.iconSize
                source: resultDelegate.model.iconName || Const.DEFAULT_ICON
                shadowEnabled: listView.cellStyle.shadowEnabled
                opacity: resultDelegate.itemHidden ? Const.HIDDEN_RESULT_OPACITY : 1.0
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0

                RowLayout {
                    Layout.fillWidth: true
                    // KRunner-style: a result flagged multiLine (the dictionary
                    // runner and similar) wraps to its full text; everything else
                    // stays one elided line. The line count is fixed per result —
                    // it doesn't change on selection, so selecting a row never
                    // shifts the others (no jitter, no skipped rows) (#189).
                    WrappingLabel {
                        objectName: "resultName"
                        // Runner results: a web page or bookmark chooses them, never markup.
                        textFormat: Text.PlainText
                        opacity: resultDelegate.itemHidden ? Const.SECONDARY_TEXT_OPACITY : 1.0
                        text: resultDelegate.model.name || ""
                        lines: resultDelegate.model.multiLine ? 8 : 1
                        color: resultDelegate.labelColor
                        font.pointSize: Kirigami.Theme.defaultFont.pointSize * listView.cellStyle.fontScale
                    }
                    // Top-aligned so the indicator and pills stay beside the first
                    // line when a long result name wraps to several lines (#183),
                    // rather than floating to the middle of the grown row.
                    // Hidden indicator, beside the dimmed icon and name.
                    Kirigami.Icon {
                        visible: resultDelegate.itemHidden
                        source: "view-hidden"
                        implicitWidth: Kirigami.Units.iconSizes.small
                        implicitHeight: Kirigami.Units.iconSizes.small
                        Layout.alignment: Qt.AlignTop
                    }
                    // Source badge only (flatpak/snap/…); shown just for non-system
                    // sources, so most rows carry no pill. The per-row category
                    // pill was dropped (#189): redundant with the section header,
                    // and it stole width from long result text.
                    InfoChip {
                        visible: InstallSource.shownOnResult(resultDelegate.model.installSource)
                        // A key, shown through js/installsource.js (A5-DS).
                        text: InstallSource.label(resultDelegate.model.installSource, listView._t)
                        Layout.alignment: Qt.AlignTop
                    }
                }

                // Secondary line — some runners carry the detail here instead of
                // the name; wraps with the name when the result is multiLine.
                WrappingLabel {
                    textFormat: Text.PlainText
                    text: resultDelegate.model.subtext || ""
                    lines: resultDelegate.model.multiLine ? 8 : 1
                    font: Kirigami.Theme.smallFont
                    opacity: Const.SECONDARY_TEXT_OPACITY
                    visible: text.length > 0
                    color: resultDelegate.labelColor
                }
            }

            // The two action buttons sit tight together (no largeSpacing between
            // them); the outer RowLayout spacing still separates them from the text.
            RowLayout {
                objectName: "resultActions"
                visible: listView.showActions
                spacing: 0
                Layout.alignment: Qt.AlignVCenter

                RowAction {
                    objectName: "favoriteAction"
                    // Filled star when already favourited, outline otherwise. Shown on
                    // every favouritable row, not just the selected one. Uses the
                    // rating star (emblems) rather than starred-symbolic: some themes
                    // (Qogir) ship starred-symbolic in the places context too — the
                    // "Starred folder" glyph — and the lookup can resolve to that wrong
                    // icon (#200). rating/rating-unrated is an unambiguous plain star in
                    // Breeze + Qogir, with the Breeze fallback covering other themes.
                    visible: resultDelegate.favoritable
                    live: resultDelegate.inReach
                    iconName: resultDelegate.isFavorite ? "rating" : "rating-unrated"
                    tip: resultDelegate.isFavorite
                        ? i18nd("dev.xarbit.appgrid", "Remove from Favorites")
                        : i18nd("dev.xarbit.appgrid", "Add to Favorites")
                    onTriggered: {
                        if (listView.favoritesManager)
                            listView.favoritesManager.toggleFavorite(resultDelegate.favoriteId)
                    }
                }

                RowAction {
                    objectName: "menuAction"
                    // App context menu (Pin / Add to Desktop / Hide / …) for
                    // anything app-shaped — native AppFilterModel rows AND
                    // runner rows whose .desktop URL we resolved a storageId
                    // out of. Runner-action overflow only for runner rows
                    // that actually expose secondary actions (calculator yes,
                    // most other runners no — empty menu otherwise).
                    visible: resultDelegate.actsLikeApp
                             || resultDelegate.favoritable
                             || resultDelegate.model.isRunnerAction === true
                             || (resultDelegate.model.runnerActionsCount || 0) > 0
                    live: resultDelegate.inReach
                    iconName: "overflow-menu"
                    tip: i18nd("dev.xarbit.appgrid", "More options")
                    onTriggered: {
                        if (resultDelegate.actsLikeApp) {
                            listView.contextMenuRequested(resultDelegate.model.index,
                                                          resultDelegate.model.storageId || "",
                                                          resultDelegate.model.desktopFile || "")
                        } else {
                            listView.runnerContextMenuRequested(resultDelegate.model.index)
                        }
                    }
                }
            }
        }

    }
}

