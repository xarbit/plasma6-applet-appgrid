/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Plasmoid-free body of the Layout settings page: what goes where - the
    grid's size and the categories. How it looks is the Appearance page's.
    Hosts inject `configuration` (read/write) and place this FormLayout inside
    their own scrollable page. Value bindings depend on `revision` so a host
    can force a re-read after revert / load-defaults.
*/

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

import org.kde.kirigami as Kirigami

import "../js/constants.js" as Const
import "../js/features.js" as FeatureRules

Kirigami.FormLayout {
    id: root

    // -- Injected context --------------------------------------------------
    property var configuration
    // Each setting's {min, max}, from the settings' definition (main.xml,
    // through SharedSettings::ranges): not spelt again here (review
    // 2026-12-15, F19-SO).
    required property var ranges
    property int revision: 0
    // The window's columns and rows: not for a Panel widget's popup, which
    // keeps the size it is dragged to.
    property bool gridSizeSettings: true
    // The menu tree (MenuTreeModel), for "Restore an earlier menu…"; null
    // where the host has none - then it is not offered.
    property var menuTree: null

    // -- Size --

    Item {
        Kirigami.FormData.isSection: true
        Kirigami.FormData.label: i18ndc("dev.xarbit.appgrid", "@title:group", "Size")
    }
    QQC2.SpinBox {
        id: gridColumns
        objectName: "gridColumns"
        visible: root.gridSizeSettings
        Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Icons per row:")
        from: root.ranges.gridColumns.min; to: root.ranges.gridColumns.max
        value: { void root.revision; return root.configuration.gridColumns }
        onValueModified: root.configuration.gridColumns = value
    }
    QQC2.SpinBox {
        id: gridRows
        objectName: "gridRows"
        visible: root.gridSizeSettings
        Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Visible rows:")
        from: root.ranges.gridRows.min; to: root.ranges.gridRows.max
        value: { void root.revision; return root.configuration.gridRows }
        onValueModified: root.configuration.gridRows = value
    }
    QQC2.ComboBox {
        id: iconSize
        Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Icon size:")
        model: [i18nd("dev.xarbit.appgrid", "Small"), i18nd("dev.xarbit.appgrid", "Medium"), i18nd("dev.xarbit.appgrid", "Large")]
        currentIndex: { void root.revision; return root.configuration.iconSize }
        onActivated: root.configuration.iconSize = currentIndex
    }
    // Said the positive way round: the setting (independentTextSize) is the
    // exception, the icons alone.
    QQC2.CheckBox {
        id: scaleWholeLauncher
        objectName: "scaleWholeLauncher"
        text: i18nd("dev.xarbit.appgrid", "Scale the whole launcher with the icon size")
        checked: { void root.revision; return !root.configuration.independentTextSize }
        onToggled: root.configuration.independentTextSize = !checked
        QQC2.ToolTip.text: i18nd("dev.xarbit.appgrid",
            "The search field, the category buttons and the search results grow and shrink with the icons. Off, only the app icons change size.")
        QQC2.ToolTip.visible: hovered
        QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
    }
    QQC2.CheckBox {
        id: reduceGridSpacing
        text: i18nd("dev.xarbit.appgrid", "Reduce grid spacing")
        checked: { void root.revision; return root.configuration.reduceGridSpacing }
        onToggled: root.configuration.reduceGridSpacing = checked
        QQC2.ToolTip.text: i18nd("dev.xarbit.appgrid",
            "Pack the app grid more tightly by using a narrower cell width. Long single-word names may wrap to a second line sooner.")
        QQC2.ToolTip.visible: hovered
        QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
    }

    // -- Categories --

    Item {
        Kirigami.FormData.isSection: true
        Kirigami.FormData.label: i18ndc("dev.xarbit.appgrid", "@title:group", "Categories")
    }
    QQC2.ComboBox {
        id: categoryView
        objectName: "categoryView"
        Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Arrange apps:")
        model: [i18ndc("dev.xarbit.appgrid", "@item:inlistbox how the apps show", "All apps in one grid"),
                i18ndc("dev.xarbit.appgrid", "@item:inlistbox how the apps show", "Sections by category"),
                i18ndc("dev.xarbit.appgrid", "@item:inlistbox how the apps show", "Groups by category")]
        currentIndex: { void root.revision; return root.configuration.categoryView }
        onActivated: root.configuration.categoryView = currentIndex
    }
    // What the chosen arrangement looks like: the names alone did not say.
    SettingNote {
        objectName: "categoryViewDescription"
        text: [i18nd("dev.xarbit.appgrid", "The category tabs filter the grid."),
               i18nd("dev.xarbit.appgrid", "Every category under its own heading, one below the other."),
               i18nd("dev.xarbit.appgrid", "One tile per category; open it to see its apps.")][Math.max(0, categoryView.currentIndex)] ?? ""
    }
    // Edit the KDE menu's categories in AppGrid (docs/menu-editing.md): in
    // every arrangement, each offering what it shows.
    QQC2.CheckBox {
        id: arrangeSystemCategories
        objectName: "arrangeSystemCategories"
        text: i18nd("dev.xarbit.appgrid", "Arrange system categories with AppGrid")
        checked: { void root.revision; return root.configuration.arrangeSystemCategories }
        onToggled: root.configuration.arrangeSystemCategories = checked
    }
    // Always shown: what it changes reaches beyond AppGrid.
    SettingNote {
        objectName: "arrangeSystemCategoriesDescription"
        text: i18nd("dev.xarbit.appgrid", "Edits are made in your KDE application menu itself, so Kickoff, Kicker and the Menu Editor change too. Restore an Earlier Menu takes them back.")
    }
    // The menu as it was before a change: offered while there is one, with
    // the setting on or off - turned off, it is still the way back.
    QQC2.Button {
        id: restoreMenu
        objectName: "restoreMenu"
        visible: !!root.menuTree
        text: i18ndc("dev.xarbit.appgrid", "@action:button", "Restore an Earlier Menu…")
        icon.name: "edit-undo-history"
        onClicked: menuStates.open()
    }
    MenuStatesDialog {
        id: menuStates
        objectName: "menuStates"
        menuTree: root.menuTree
    }
    QQC2.ComboBox {
        id: sortMode
        objectName: "sortMode"
        // Alphabetical or Most Used, which needs the usage history: without
        // it, no choice (General - Features).
        visible: root.usageHistory
        Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Sort order:")
        // The flat grid's: the category views follow the menu editor's order.
        enabled: categoryView.currentIndex === Const.CategoryView.Flat
        model: [i18nd("dev.xarbit.appgrid", "Alphabetical"), i18nd("dev.xarbit.appgrid", "Most Used")]
        currentIndex: { void root.revision; return root.configuration.sortMode }
        onActivated: root.configuration.sortMode = currentIndex
    }
    SettingNote {
        objectName: "sortModeHint"
        visible: root.usageHistory && !sortMode.enabled
        text: i18nd("dev.xarbit.appgrid", "Only with all apps in one grid: the sections and groups keep the order of the menu editor. Change Arrange apps above.")
    }
    readonly property bool usageHistory: { void root.revision; return root.configuration.enableUsageHistory }
    // Without All the bar always shows where a tab filters or roots the
    // view (Features.categoryBar): no choice. The sections keep it.
    readonly property bool barForced: {
        void root.revision
        return FeatureRules.categoriesAreTheTabs({ enableAllApps: root.configuration.enableAllApps,
                                                   sections: root.configuration.categoryView === Const.CategoryView.Titles })
    }
    readonly property bool barShown: { void root.revision; return root.configuration.showCategoryBar || root.barForced }
    QQC2.CheckBox {
        id: showCategoryBar
        objectName: "showCategoryBar"
        visible: !root.barForced
        text: i18nd("dev.xarbit.appgrid", "Show the category bar")
        checked: { void root.revision; return root.configuration.showCategoryBar }
        onToggled: root.configuration.showCategoryBar = checked
    }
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
        text: i18nd("dev.xarbit.appgrid", "The tab style and these two need the category bar: turn on Show the category bar above.")
    }
}
