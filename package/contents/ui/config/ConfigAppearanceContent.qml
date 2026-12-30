/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Plasmoid-free body of the Appearance settings page: where the launcher's
    bars stand, how its grid is arranged and how large it is, how it looks
    and moves, over a preview of it (owner, 2026-12-21: the Layout page is part of it). Hosts
    inject `configuration` (read/write) and give it their page: it scrolls
    itself (PreviewPage). Value bindings depend on `revision` so a host can
    force a re-read after revert / load-defaults.
*/

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

import org.kde.kcmutils as KCM
import org.kde.kirigami as Kirigami
import dev.xarbit.appgrid.models

import "../js/barplacement.js" as Placement
import "../js/constants.js" as Const
import "../js/features.js" as FeatureRules

PreviewPage {
    id: root

    // -- Injected context --------------------------------------------------
    property var configuration
    // Each setting's {min, max}, from the settings' definition (main.xml,
    // through SharedSettings::ranges): not spelt again here.
    required property var ranges
    property int revision: 0
    // The window's columns and rows: not for a Panel widget's popup, which
    // keeps the size it is dragged to.
    property bool gridSizeSettings: true
    // () -> the menu's categories, in order, as {name, icon, key}
    // (AppGridController.categoryList), for the preview; null: none.
    property var categoryList: null

    readonly property int arrangement: { void root.revision; return root.configuration.categoryView }
    readonly property bool usageHistory: { void root.revision; return root.configuration.enableUsageHistory }
    // Without All the bar always shows where a tab filters or roots the
    // view (Features.categoryBar): no choice. The sections keep it.
    // The launcher's rule (js/features.js), not one of its own.
    readonly property var _rule: {
        void root.revision
        return { enableAllApps: root.configuration.enableAllApps, showCategoryBar: root.configuration.showCategoryBar,
                 sections: root.configuration.categoryView === Const.CategoryView.Titles }
    }
    readonly property bool barForced: FeatureRules.categoriesAreTheTabs(_rule)
    readonly property bool barShown: FeatureRules.categoryBar(_rule)

    // Which session actions the preview shows.
    SessionControl { id: session }

    // Asked anew each time the page is opened: the menu may have changed.
    readonly property var _allCategories: visible && categoryList ? categoryList() : []
    // Without the empty ones where the launcher hides them.
    readonly property var _categories: { void root.revision; return root.configuration.hideEmptyCategories ? _allCategories.filter(c => !c.empty) : _allCategories }
    // What the preview draws (LauncherPreview.look).
    readonly property var _look: {
        void root.revision
        const c = root.configuration
        const recentsOn = FeatureRules.recents(Object.assign({ showRecentApps: c.showRecentApps, usageHistory: c.enableUsageHistory,
                                                               favorites: c.enableFavorites }, root._rule))
        const recentsOnFavorites = recentsOn && FeatureRules.recentsOnFavorites(Object.assign({ favorites: c.enableFavorites }, root._rule),
                                                                                  c.startTab === 1)
        return {
            arrangement: c.categoryView,
            columns: root.gridSizeSettings ? c.gridColumns : Const.POPUP_COLUMNS,
            rows: root.gridSizeSettings ? c.gridRows : Const.POPUP_ROWS,
            iconSize: c.iconSize, independentTextSize: c.independentTextSize, reduceGridSpacing: c.reduceGridSpacing,
            bar: root.barShown, barDisplay: c.categoryBarDisplay, allTab: FeatureRules.allApps(root._rule), favoritesTab: c.enableFavorites,
            favoritesFirst: c.startTab === 1,
            placement: c.barPlacement, actionsBeside: c.actionsBesideSearch, actions: c.showActions && !c.actionsBesideSearch,
            dividers: c.showDividers, titles: c.showSectionTitles, scrollbars: c.showScrollbars,
            shadow: c.iconShadow, highlight: c.hoverHighlight,
            // The row is on, and it is the Favorites tab's: the picture
            // shows All, without it then, at the launcher's height.
            recents: recentsOn && !recentsOnFavorites,
            recentsOn: recentsOn,
            recentsOnFavorites: recentsOnFavorites,
            hoverAnimation: c.hoverAnimation, ownSpeed: c.iconsOwnSpeed
        }
    }

    compactHeight: Kirigami.Units.gridUnit * 11
    preview: LauncherPreview {
        id: launcherPreview
        objectName: "launcherPreview"
        anchors.fill: parent
        look: root._look
        categories: root._categories
        searchBar: PreviewSearchBar {
            configuration: root.configuration
            revision: root.revision
            rowWidth: launcherPreview.rowWidth
            availability: session.availability
            actionsShown: root._look.actionsBeside && root.configuration.showActions
        }
        actionBar: PreviewStrip {
            ownBar: true
            configuration: root.configuration
            revision: root.revision
            rowWidth: launcherPreview.rowWidth
            availability: session.availability
        }
    }

    SectionTitle {
        text: i18ndc("dev.xarbit.appgrid", "@title:group where the launcher's bars stand", "Placement")
        iconName: "distribute-vertical-equal"
    }
    PlacementList {
        objectName: "placement"
        Layout.fillWidth: true
        placement: root._look.placement
        actionsBeside: root._look.actionsBeside
        actionsBefore: { void root.revision; return root.configuration.actionsBeforeSearch }
        actionsShown: { void root.revision; return root.configuration.showActions }
        categoriesShown: root.barShown
        categoriesForced: root.barForced
        onPlaced: placement => root.configuration.barPlacement = placement
        onActionsPlaceRequested: (beside, before) => {
            root.configuration.actionsBesideSearch = beside
            if (beside)
                root.configuration.actionsBeforeSearch = before
        }
        onActionsShownRequested: shown => root.configuration.showActions = shown
        onCategoriesShownRequested: shown => root.configuration.showCategoryBar = shown
    }
    SettingNote {
        Layout.maximumWidth: -1
        horizontalAlignment: Text.AlignHCenter
        text: i18nd("dev.xarbit.appgrid", "Above the line stands at the top, below it at the bottom.")
    }
    // Why the switch is greyed out.
    SettingNote {
        objectName: "categoryBarForcedNote"
        Layout.maximumWidth: -1
        horizontalAlignment: Text.AlignHCenter
        visible: root.barForced
        text: i18nd("dev.xarbit.appgrid", "The category bar always shows while the All applications tab is off.")
    }
    SettingNote {
        objectName: "compactPlacementNote"
        Layout.maximumWidth: -1
        horizontalAlignment: Text.AlignHCenter
        visible: { void root.revision; return root.gridSizeSettings && root.configuration.hideGridWhenEmpty && Placement.searchBelow(Placement.order(root._look.placement)) }
        text: i18nd("dev.xarbit.appgrid", "In compact mode (General → Startup) the search field stays at the top.")
    }

    SectionTitle {
        text: i18ndc("dev.xarbit.appgrid", "@title:group", "Grid")
        iconName: "view-grid-symbolic"
    }
    // How the apps are arranged, each as it looks.
    RowLayout {
        id: arrangements
        objectName: "categoryView"
        Layout.fillWidth: true
        spacing: Kirigami.Units.largeSpacing
        Accessible.role: Accessible.Grouping
        Accessible.name: i18nd("dev.xarbit.appgrid", "Arrange apps as")
        Repeater {
            model: [i18ndc("dev.xarbit.appgrid", "@option:radio how the apps show", "One grid"),
                    i18ndc("dev.xarbit.appgrid", "@option:radio how the apps show", "Sections by category"),
                    i18ndc("dev.xarbit.appgrid", "@option:radio how the apps show", "Groups by category")]
            delegate: PictureChoice {
                id: choice
                required property int index
                required property string modelData
                objectName: "arrangement" + index
                // All as wide, whatever their names.
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: 1
                text: modelData
                chosen: root.arrangement === index
                onPicked: root.configuration.categoryView = index
                picture: LauncherPreview {
                    decoration: true
                    // Always the same picture but for what it offers.
                    look: ({ arrangement: choice.index, columns: 4, rows: 3, iconSize: 2, independentTextSize: false, reduceGridSpacing: false,
                             bar: true, barDisplay: 3, allTab: choice.index !== Const.CategoryView.Titles, favoritesTab: true, dividers: true, titles: true, scrollbars: false, shadow: false, highlight: false,
                             recents: false, hoverAnimation: Const.HoverAnimation.None, ownSpeed: false })
                    categories: root._categories
                    maximumHeight: Kirigami.Units.gridUnit * 8
                }
            }
        }
    }

    Kirigami.FormLayout {
        id: gridForm
        Layout.fillWidth: true
        Layout.topMargin: Kirigami.Units.largeSpacing * 2

        // Room between the rows that belong together (owner, 2026-12-21).
        component Gap: Item {
            Kirigami.FormData.isSection: true
            implicitHeight: Kirigami.Units.largeSpacing
        }

        RowLayout {
            visible: root.gridSizeSettings
            Kirigami.FormData.label: i18ndc("dev.xarbit.appgrid", "@label:spinbox the grid's size, icons per row and rows", "Grid:")
            spacing: Kirigami.Units.smallSpacing
            QQC2.SpinBox {
                id: gridColumns
                objectName: "gridColumns"
                visible: root.gridSizeSettings
                from: root.ranges.gridColumns.min; to: root.ranges.gridColumns.max
                value: { void root.revision; return root.configuration.gridColumns }
                onValueModified: root.configuration.gridColumns = value
                Accessible.name: i18nd("dev.xarbit.appgrid", "Icons per row")
            }
            QQC2.Label { text: i18ndc("dev.xarbit.appgrid", "@label after a number, before \"× [number] rows\"", "icons per row ×") }
            QQC2.SpinBox {
                id: gridRows
                objectName: "gridRows"
                visible: root.gridSizeSettings
                from: root.ranges.gridRows.min; to: root.ranges.gridRows.max
                value: { void root.revision; return root.configuration.gridRows }
                onValueModified: root.configuration.gridRows = value
                Accessible.name: i18nd("dev.xarbit.appgrid", "Visible rows")
            }
            QQC2.Label { text: i18ndc("dev.xarbit.appgrid", "@label after a number of rows", "rows") }
        }
        Gap { visible: root.gridSizeSettings }
        // The default first.
        ButtonChoice {
            objectName: "iconSize"
            Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Icon size:")
            Accessible.name: i18nd("dev.xarbit.appgrid", "Icon size")
            options: [{ value: 2, text: i18nd("dev.xarbit.appgrid", "Large") }, { value: 1, text: i18nd("dev.xarbit.appgrid", "Medium") },
                      { value: 0, text: i18nd("dev.xarbit.appgrid", "Small") }]
            value: { void root.revision; return root.configuration.iconSize }
            onPicked: value => root.configuration.iconSize = value
        }
        HelpCheckBox {
            id: scaleWholeLauncher
            objectName: "scaleWholeLauncher"
            text: i18nd("dev.xarbit.appgrid", "Scale the whole launcher with the icon size")
            checked: { void root.revision; return !root.configuration.independentTextSize }
            onToggled: root.configuration.independentTextSize = !checked
            help: i18nd("dev.xarbit.appgrid",
                "The search field, the category buttons and the search results grow and shrink with the icons. Off, only the app icons change size.")
        }
        HelpCheckBox {
            id: reduceGridSpacing
            text: i18nd("dev.xarbit.appgrid", "Reduce grid spacing")
            checked: { void root.revision; return root.configuration.reduceGridSpacing }
            onToggled: root.configuration.reduceGridSpacing = checked
            help: i18nd("dev.xarbit.appgrid",
                "Pack the app grid more tightly by using a narrower cell width. Long single-word names may wrap to a second line sooner.")
        }
        Gap { visible: sortMode.visible }
        QQC2.ComboBox {
            id: sortMode
            objectName: "sortMode"
            // Alphabetical or Most Used, which needs the usage history: without
            // it, no choice (General - Features). The flat grid's only: the category
            // views follow the menu editor's order (owner, 2026-12-21).
            visible: root.usageHistory && root.arrangement === Const.CategoryView.Flat
            Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Sort order:")
            model: [i18nd("dev.xarbit.appgrid", "Alphabetical"), i18nd("dev.xarbit.appgrid", "Most Used")]
            currentIndex: { void root.revision; return root.configuration.sortMode }
            onActivated: root.configuration.sortMode = currentIndex
        }
    }

    SectionTitle {
        text: i18ndc("dev.xarbit.appgrid", "@title:group", "Category Bar")
        iconName: "view-list-icons-symbolic"
    }
    Kirigami.FormLayout {
        Layout.fillWidth: true
        QQC2.ComboBox {
            id: categoryBarDisplay
            objectName: "categoryBarDisplay"
            Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Tab style:")
            enabled: root.barShown
            textRole: "text"
            valueRole: "value"
            // Values are stable enum ids (1 = legacy "Text only", folded into
            // Default now that the anchor tabs are always icon-only), so the
            // box maps by value rather than row index.
            model: [
                { value: 0, text: i18nd("dev.xarbit.appgrid", "Default") },
                { value: 2, text: i18nd("dev.xarbit.appgrid", "Icon and text") },
                { value: 3, text: i18nd("dev.xarbit.appgrid", "Icon only") },
            ]
            onActivated: root.configuration.categoryBarDisplay = currentValue
            // Install the currentIndex binding once the model is ready, so the
            // first evaluation can actually find the stored value (an inline
            // binding evaluates during creation before the model is assigned and
            // sticks at the fallback). Falls back to Default (0) for a value not
            // in the model — e.g. the dropped legacy "Text only" (1).
            Component.onCompleted: currentIndex = Qt.binding(function() {
                void root.revision
                return Math.max(0, indexOfValue(root.configuration.categoryBarDisplay))
            })
        }
        QQC2.CheckBox {
            id: hideEmptyCategories
            Layout.leftMargin: Kirigami.Units.gridUnit
            text: i18nd("dev.xarbit.appgrid", "Hide empty categories")
            enabled: root.barShown
            checked: { void root.revision; return root.configuration.hideEmptyCategories }
            onToggled: root.configuration.hideEmptyCategories = checked
        }
        QQC2.CheckBox {
            id: openCategoryOnHover
            Layout.leftMargin: Kirigami.Units.gridUnit
            text: i18nd("dev.xarbit.appgrid", "Open categories on hover")
            enabled: root.barShown
            checked: { void root.revision; return root.configuration.openCategoryOnHover }
            onToggled: root.configuration.openCategoryOnHover = checked
        }
        SettingNote {
            objectName: "categoryBarHint"
            visible: !root.barShown
            text: i18nd("dev.xarbit.appgrid", "These need the category bar: switch it on under Placement above.")
        }
    }

    SectionTitle {
        text: i18ndc("dev.xarbit.appgrid", "@title:group", "Accents and Style")
        iconName: "draw-brush-symbolic"
    }
    GridLayout {
        Layout.alignment: Qt.AlignHCenter
        columns: root.width > Kirigami.Units.gridUnit * 28 ? 2 : 1
        columnSpacing: Kirigami.Units.gridUnit * 2
        rowSpacing: Kirigami.Units.largeSpacing
        QQC2.CheckBox {
            id: showDividers
            text: i18nd("dev.xarbit.appgrid", "Divider lines")
            checked: { void root.revision; return root.configuration.showDividers }
            onToggled: root.configuration.showDividers = checked
        }
        // The categories' titles in the sections stay: they are what the view
        // shows.
        QQC2.CheckBox {
            id: showSectionTitles
            objectName: "showSectionTitles"
            text: i18nd("dev.xarbit.appgrid", "Section titles")
            checked: { void root.revision; return root.configuration.showSectionTitles }
            onToggled: root.configuration.showSectionTitles = checked
        }
        QQC2.CheckBox {
            id: showScrollbars
            text: i18nd("dev.xarbit.appgrid", "Scrollbars")
            checked: { void root.revision; return root.configuration.showScrollbars }
            onToggled: root.configuration.showScrollbars = checked
        }
        HelpCheckBox {
            id: showTooltips
            text: i18nd("dev.xarbit.appgrid", "Tooltips on app icons")
            checked: { void root.revision; return root.configuration.showTooltips }
            onToggled: root.configuration.showTooltips = checked
            help: i18nd("dev.xarbit.appgrid",
                "What an app is, under the pointer, for the apps in the grid and the recently used ones. The tooltips on buttons always show.")
        }
        QQC2.CheckBox {
            id: iconShadow
            text: i18nd("dev.xarbit.appgrid", "Drop shadow behind app icons")
            checked: { void root.revision; return root.configuration.iconShadow }
            onToggled: root.configuration.iconShadow = checked
        }
        QQC2.CheckBox {
            id: hoverHighlight
            text: i18nd("dev.xarbit.appgrid", "Highlight icons on hover")
            checked: { void root.revision; return root.configuration.hoverHighlight }
            onToggled: root.configuration.hoverHighlight = checked
        }
    }

    SectionTitle {
        text: i18ndc("dev.xarbit.appgrid", "@title:group", "Animations")
        iconName: "media-playback-start-symbolic"
    }
    Kirigami.FormLayout {
        Layout.fillWidth: true
        twinFormLayouts: gridForm

        QQC2.ComboBox {
            id: hoverAnimation
            objectName: "hoverAnimation"
            Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Icon hover:")
            // By value, not by place in the list.
            textRole: "text"
            valueRole: "value"
            model: [
                { value: Const.HoverAnimation.None, text: i18nd("dev.xarbit.appgrid", "None") },
                { value: Const.HoverAnimation.Shake, text: i18nd("dev.xarbit.appgrid", "Shake") },
                { value: Const.HoverAnimation.Grow, text: i18nd("dev.xarbit.appgrid", "Grow") },
                { value: Const.HoverAnimation.Bounce, text: i18nd("dev.xarbit.appgrid", "Bounce") },
                { value: Const.HoverAnimation.Spin, text: i18nd("dev.xarbit.appgrid", "Spin") },
                { value: Const.HoverAnimation.Shuffle, text: i18nd("dev.xarbit.appgrid", "Shuffle") }
            ]
            onActivated: root.configuration.hoverAnimation = currentValue
            // Bound once the model is there, as the tab-style box does: inline,
            // the first evaluation ran before it and stuck at None.
            Component.onCompleted: currentIndex = Qt.binding(function() {
                void root.revision
                return Math.max(0, indexOfValue(root.configuration.hoverAnimation))
            })
        }

        QQC2.CheckBox {
            id: shakeOnOpen
            Layout.leftMargin: Kirigami.Units.gridUnit
            text: i18nd("dev.xarbit.appgrid", "Animate icons when the launcher opens")
            enabled: hoverAnimation.currentValue !== Const.HoverAnimation.None
            checked: { void root.revision; return root.configuration.shakeOnOpen }
            onToggled: root.configuration.shakeOnOpen = checked
        }
        // Plasma's speed scales them - this keeps AppGrid's
        // own; with Plasma's animations off there are none either way.
        QQC2.CheckBox {
            id: iconsOwnSpeed
            objectName: "iconsOwnSpeed"
            Layout.leftMargin: Kirigami.Units.gridUnit
            text: i18nd("dev.xarbit.appgrid", "Animate icons at AppGrid's own speed, not Plasma's")
            enabled: hoverAnimation.currentValue !== Const.HoverAnimation.None
            checked: { void root.revision; return root.configuration.iconsOwnSpeed }
            onToggled: root.configuration.iconsOwnSpeed = checked
        }
        SettingNote {
            objectName: "shakeOnOpenHint"
            visible: !shakeOnOpen.enabled
            text: i18nd("dev.xarbit.appgrid", "Needs an animation: choose one under Icon hover above.")
        }

        QQC2.Button {
            Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "System:")
            text: i18nd("dev.xarbit.appgrid", "Configure Animations…")
            icon.name: "settings-configure"
            onClicked: KCM.KCMLauncher.openSystemSettings("kcm_animations")
            QQC2.ToolTip.text: i18nd("dev.xarbit.appgrid",
                "Open KDE's animation settings to change the system-wide animation speed (the slider that drives every Plasma animation, this launcher included).")
            QQC2.ToolTip.visible: hovered
            QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
        }
    }
}
