/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The launcher as the Appearance page's settings make it: laid out at its
    real size - the launcher's own cell sizes (gridmetrics.js) - and drawn as
    small as the room is. The apps are samples, no app list is read for it.
    `look` says all of it, so that the same picture serves the page's
    preview and the three small ones that offer an arrangement.
*/

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as QQC2

import org.kde.kirigami as Kirigami

import "../js/categorybardisplay.js" as Display
import "../js/constants.js" as Const
import "../js/gridmetrics.js" as GridMetrics
import "../controllers"
import "../widgets"

Item {
    id: preview

    // { arrangement (Const.CategoryView), columns, rows, iconSize,
    //   independentTextSize, reduceGridSpacing, bar, barDisplay, allTab,
    //   favoritesTab, favoritesFirst, placement, actionsBeside, actions, dividers,
    //   titles, scrollbars, shadow, highlight, recents, hoverAnimation,
    //   ownSpeed }
    required property var look
    // The menu's categories, [{ name, icon }], in order.
    property var categories: []
    // The search bar; none: a plain search field. The actions' own bar.
    property Component searchBar: null
    property Component actionBar: null
    // As tall as it gets, given the width.
    property real maximumHeight: Kirigami.Units.gridUnit * 18

    GridSizes {
        id: sizes
        preset: preview.look.iconSize
        independentTextSize: preview.look.independentTextSize
        reduceGridSpacing: preview.look.reduceGridSpacing
        columns: preview.look.columns
    }
    readonly property real _textScale: sizes.textScale
    readonly property real _icon: sizes.icon
    readonly property real _cellWidth: sizes.cellWidth
    readonly property real _cellHeight: sizes.cellHeight
    // What the launcher's rows are wide, its margins aside.
    readonly property real rowWidth: sizes.rowWidth
    readonly property int hoverAnimation: look.hoverAnimation
    readonly property real _fit: Math.min(1, width / frame.width, (height > 0 ? height : maximumHeight) / frame.height)

    implicitHeight: Math.min(maximumHeight, frame.height * Math.min(1, width / frame.width))
    // Read by its name alone, not by a hundred sample apps; the small ones
    // are their button's.
    property bool decoration: false
    Accessible.ignored: decoration
    Accessible.role: Accessible.Graphic
    Accessible.name: i18ndc("dev.xarbit.appgrid", "@info:whatsthis", "Preview of the launcher")

    // The animation chosen, once, on the icon under the pointer.
    // Not as the page opens.
    onHoverAnimationChanged: {
        if (_made)
            Qt.callLater(_animate)
    }
    property bool _made: false
    Component.onCompleted: _made = true
    function _animate() {
        // With one category or column there is no icon under the pointer.
        if (animated.target !== preview)
            animated.play()
    }

    // Names of apps, not to translate; icons any theme has.
    readonly property var _apps: [["Kate", "kate"], ["Dolphin", "system-file-manager"], ["Konsole", "utilities-terminal"], ["Spectacle", "spectacle"],
        ["Okular", "okular"], ["Gwenview", "gwenview"], ["KCalc", "accessories-calculator"], ["Elisa", "elisa"], ["Discover", "plasmadiscover"],
        ["Ark", "ark"], ["Falkon", "internet-web-browser"], ["KMail", "internet-mail"], ["Merkuro", "office-calendar"], ["KClock", "clock"],
        ["Kdenlive", "kdenlive"], ["KDE Connect", "kdeconnect"], ["KolourPaint", "kolourpaint"], ["Kamoso", "camera-web"], ["KPatience", "kpat"], ["digiKam", "digikam"]]
    function _app(index) { return _apps[index % _apps.length] }

    // One app, or a category as a group.
    component Cell: Item {
        id: cell
        required property var app // [name, icon]
        property bool group: false
        property bool hovered: false
        width: preview._cellWidth
        height: preview._cellHeight

        Rectangle {
            visible: cell.hovered && preview.look.highlight
            anchors.fill: parent
            anchors.margins: Kirigami.Units.smallSpacing
            radius: Kirigami.Units.cornerRadius
            color: Qt.alpha(Kirigami.Theme.highlightColor, 0.2)
            border.width: 1
            border.color: Kirigami.Theme.highlightColor
        }
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: Kirigami.Units.smallSpacing
            anchors.topMargin: Kirigami.Units.largeSpacing
            spacing: Kirigami.Units.smallSpacing
            Item {
                Layout.alignment: Qt.AlignHCenter
                implicitWidth: preview._icon
                implicitHeight: preview._icon
                Rectangle {
                    visible: cell.group
                    anchors.fill: parent
                    radius: Kirigami.Units.cornerRadius * 2
                    color: Qt.alpha(Kirigami.Theme.textColor, 0.1)
                }
                ShadowedIcon {
                    id: icon
                    anchors.centerIn: parent
                    width: cell.group ? preview._icon * 0.7 : preview._icon
                    height: width
                    source: cell.app[1]
                    shadowEnabled: preview.look.shadow
                    Binding {
                        when: cell.hovered
                        animated.target: icon
                    }
                }
            }
            QQC2.Label {
                Layout.fillWidth: true
                Layout.fillHeight: true
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignTop
                text: cell.app[0]
                Accessible.ignored: true
                textFormat: Text.PlainText
                elide: Text.ElideRight
                font.pointSize: Kirigami.Theme.defaultFont.pointSize * preview._textScale
            }
        }
    }
    // The current tab's look.
    component TabMark: Rectangle {
        radius: Kirigami.Units.cornerRadius
        color: Qt.alpha(Kirigami.Theme.highlightColor, 0.25)
        border.width: 1
        border.color: Kirigami.Theme.highlightColor
    }
    // All, or the favourites: an icon, whatever the tabs' style.
    component AnchorTab: Item {
        id: anchor
        property alias source: anchorIcon.source
        property bool current: false
        implicitWidth: Kirigami.Units.gridUnit * 2.2
        implicitHeight: Kirigami.Units.gridUnit * 1.8
        TabMark {
            anchors.fill: parent
            visible: anchor.current
        }
        Kirigami.Icon {
            id: anchorIcon
            anchors.centerIn: parent
            width: Kirigami.Units.iconSizes.small
            height: width
        }
    }
    component FavoritesTab: AnchorTab { source: "bookmarks-symbolic" }
    component Cells: Grid {
        id: cells
        required property int count
        property int from: 0
        property bool groups: false
        property int hoveredAt: -1
        columns: preview.look.columns
        Repeater {
            model: cells.count
            delegate: Cell {
                required property int index
                group: cells.groups
                app: cells.groups ? [preview.categories[index]?.name ?? "", preview.categories[index]?.icon ?? ""] : preview._app(cells.from + index)
                hovered: index === cells.hoveredAt
            }
        }
    }

    // The bars as the launcher has them, by its own rule.
    BarPlacement {
        id: bars
        stored: preview.look.placement ?? []
        actionsBeside: preview.look.actionsBeside !== false
        categories: preview.look.bar
        categoriesShown: preview.look.bar
        actions: preview.look.actions === true && (actionBarLoader.item as ActionStrip)?.hasActions !== false
    }
    component Divider: Kirigami.Separator {
        required property string after
        Layout.row: bars.rowOf(after) + 1
        Layout.fillWidth: true
        // From edge to edge, as in the launcher.
        Layout.leftMargin: -column.x
        Layout.rightMargin: -column.x
        visible: bars.dividers.includes(after)
        opacity: preview.look.dividers ? 1 : 0
        antialiasing: true // drawn small, else gone
    }

    IconMotion {
        id: animated
        target: preview
        hoverAnimation: preview.look.hoverAnimation
        ownSpeed: preview.look.ownSpeed
    }

    Rectangle {
        id: frame
        width: preview.rowWidth + 2 * Kirigami.Units.largeSpacing
        height: column.implicitHeight + 2 * Kirigami.Units.largeSpacing
        x: (preview.width - width * preview._fit) / 2
        scale: preview._fit
        transformOrigin: Item.TopLeft
        radius: Kirigami.Units.cornerRadius
        color: Kirigami.Theme.backgroundColor
        border.width: 1
        border.color: Qt.alpha(Kirigami.Theme.textColor, 0.25)

        GridLayout {
            id: column
            x: Kirigami.Units.largeSpacing
            y: Kirigami.Units.largeSpacing
            width: preview.rowWidth
            columns: 1
            rowSpacing: Kirigami.Units.largeSpacing

            Divider { after: "search" }
            Divider { after: "categories" }
            Divider { after: "actions" }
            Divider { after: "apps" }

            Loader {
                objectName: "previewSearchBar"
                Layout.row: bars.rowOf("search")
                Layout.fillWidth: true
                sourceComponent: preview.searchBar ?? field
                Component {
                    id: field
                    PreviewSearchField {}
                }
            }

            Loader {
                id: actionBarLoader
                objectName: "previewActionBar"
                Layout.row: bars.rowOf("actions")
                Layout.fillWidth: true
                // By the setting: whether it has any is asked of what it loads.
                active: preview.look.actions === true && preview.look.actionsBeside === false
                visible: bars.shown.includes("actions")
                sourceComponent: preview.actionBar
            }

            RowLayout {
                objectName: "previewBar"
                Layout.row: bars.rowOf("categories")
                visible: preview.look.bar
                Layout.fillWidth: true
                Layout.maximumWidth: preview.rowWidth
                spacing: Kirigami.Units.smallSpacing
                clip: true
                FavoritesTab {
                    objectName: "previewFavoritesFirst"
                    visible: preview.look.favoritesTab && !!preview.look.favoritesFirst
                }
                AnchorTab {
                    objectName: "previewAllTab"
                    visible: preview.look.allTab
                    source: "applications-all-symbolic"
                    current: true
                }
                Repeater {
                    // As many as there is room for beside the others,
                    // roughly: the launcher's bar scrolls.
                    model: Math.min(preview.categories.length, preview.look.columns - (preview.look.favoritesTab ? 1 : 0))
                    delegate: Item {
                        id: tab
                        required property int index
                        readonly property var category: preview.categories[index] ?? { name: "", icon: "" }
                        Layout.fillWidth: true
                        implicitWidth: tabRow.implicitWidth + 2 * Kirigami.Units.smallSpacing
                        implicitHeight: Kirigami.Units.gridUnit * 1.8
                        // Without All the first category is the current one.
                        TabMark {
                            anchors.fill: parent
                            visible: !preview.look.allTab && tab.index === 0
                        }
                        RowLayout {
                            id: tabRow
                            anchors.centerIn: parent
                            width: Math.min(implicitWidth, tab.width)
                            spacing: Kirigami.Units.smallSpacing
                            Kirigami.Icon {
                                objectName: "previewTabIcon"
                                visible: Display.showsIcon(preview.look.barDisplay, false)
                                implicitWidth: Kirigami.Units.iconSizes.small
                                implicitHeight: implicitWidth
                                source: tab.category.icon
                            }
                            QQC2.Label {
                                objectName: "previewTabLabel"
                                visible: Display.showsText(preview.look.barDisplay, false)
                                Layout.fillWidth: true
                                Layout.maximumWidth: Kirigami.Units.gridUnit * 6
                                text: tab.category.name
                                Accessible.ignored: true
                                textFormat: Text.PlainText
                                elide: Text.ElideRight
                            }
                        }
                    }
                }
                FavoritesTab {
                    objectName: "previewFavoritesTab"
                    visible: preview.look.favoritesTab && !preview.look.favoritesFirst
                }
            }
            // The rows the settings give, the recents among them, at the
            // launcher's height (GridMetrics.rowsChrome).
            Item {
                objectName: "previewApps"
                Layout.row: bars.rowOf("apps")
                Layout.fillWidth: true
                implicitHeight: preview._cellHeight * preview.look.rows + GridMetrics.rowsChrome({
                    recents: preview.look.recentsOn,
                    recentsOnFavorites: preview.look.recentsOnFavorites,
                    sections: preview.look.arrangement === Const.CategoryView.Titles,
                    titles: preview.look.titles,
                    cellHeight: preview._cellHeight,
                    titleHeight: previewTitleMetric.implicitHeight,
                    dividerHeight: previewDividerMetric.implicitHeight,
                    smallSpacing: Kirigami.Units.smallSpacing,
                    largeSpacing: Kirigami.Units.largeSpacing
                })
                clip: true

                SectionLabel { id: previewTitleMetric; objectName: "previewTitleMetric"; visible: false; text: "M" }
                HorizontalDivider { id: previewDividerMetric; objectName: "previewDividerMetric"; visible: false }

                Column {
                    width: parent.width
                    // The Recently Used row as RecentAppsHeader lays it out,
                    // so the rows below end where the launcher's do.
                    Column {
                        objectName: "previewRecents"
                        width: parent.width
                        visible: preview.look.recents
                        spacing: Kirigami.Units.smallSpacing
                        SectionLabel {
                            visible: preview.look.titles
                            leftPadding: Kirigami.Units.largeSpacing
                            text: i18nd("dev.xarbit.appgrid", "Recently Used")
                            Accessible.ignored: true
                        }
                        Cells {
                            count: preview.look.recents ? preview.look.columns : 0
                            from: 7
                        }
                        HorizontalDivider {
                            width: parent.width
                            opacity: preview.look.dividers ? 1 : 0
                        }
                        SectionLabel {
                            visible: preview.look.titles && preview.look.arrangement !== Const.CategoryView.Titles
                            leftPadding: Kirigami.Units.largeSpacing
                            text: i18nd("dev.xarbit.appgrid", "All Apps")
                            Accessible.ignored: true
                        }
                        Item { width: 1; height: Kirigami.Units.smallSpacing }
                    }
                    Loader {
                        width: parent.width
                        sourceComponent: preview.look.arrangement === Const.CategoryView.Titles ? sections
                                       : preview.look.arrangement === Const.CategoryView.Folders ? groups : flat
                    }
                    Component {
                        id: flat
                        Cells { count: preview.look.columns * preview.look.rows; hoveredAt: 1 }
                    }
                    Component {
                        id: groups
                        Cells { count: Math.min(preview.categories.length, preview.look.columns * preview.look.rows); groups: true; hoveredAt: 1 }
                    }
                    Component {
                        id: sections
                        Column {
                            width: parent.width
                            Repeater {
                                model: Math.min(preview.categories.length, preview.look.rows)
                                // As CategoryGridView's headers: the divider
                                // closing the section before, the title's gaps.
                                delegate: Column {
                                    id: section
                                    required property int index
                                    width: parent.width
                                    Item {
                                        width: 1
                                        height: Kirigami.Units.smallSpacing
                                        visible: section.index > 0
                                    }
                                    HorizontalDivider {
                                        width: parent.width
                                        visible: section.index > 0
                                        opacity: preview.look.dividers ? 1 : 0
                                    }
                                    SectionLabel {
                                        objectName: "previewSectionTitle" + section.index
                                        leftPadding: Kirigami.Units.largeSpacing
                                        topPadding: (section.index > 0 || preview.look.recents) ? Kirigami.Units.largeSpacing : 0
                                        bottomPadding: Kirigami.Units.smallSpacing
                                        text: preview.categories[section.index]?.name ?? ""
                                        Accessible.ignored: true
                                    }
                                    Cells {
                                        // Not every section fills its row.
                                        count: Math.max(1, preview.look.columns - section.index % 3)
                                        from: section.index * 5
                                        hoveredAt: section.index === 0 ? 1 : -1
                                    }
                                }
                            }
                        }
                    }
                }
                Rectangle {
                    objectName: "previewScrollbar"
                    visible: preview.look.scrollbars
                    anchors.right: parent.right
                    width: Kirigami.Units.smallSpacing
                    height: parent.height / 3
                    radius: width / 2
                    color: Kirigami.Theme.textColor
                    opacity: 0.4
                }
            }
        }
    }
}
