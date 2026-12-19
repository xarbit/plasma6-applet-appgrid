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

Kirigami.FormLayout {
    id: root

    // -- Injected context --------------------------------------------------
    property var configuration
    // Each setting's {min, max}, from the settings' definition (main.xml,
    // through SharedSettings::ranges): not spelt again here (review
    // 2026-12-15, F19-SO).
    required property var ranges
    property int revision: 0

    // -- Size --

    Item {
        Kirigami.FormData.isSection: true
        Kirigami.FormData.label: i18ndc("dev.xarbit.appgrid", "@title:group", "Size")
    }
    QQC2.SpinBox {
        id: gridColumns
        objectName: "gridColumns"
        Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Icons per row:")
        from: root.ranges.gridColumns.min; to: root.ranges.gridColumns.max
        value: { void root.revision; return root.configuration.gridColumns }
        onValueModified: root.configuration.gridColumns = value
    }
    QQC2.SpinBox {
        id: gridRows
        objectName: "gridRows"
        Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Visible rows:")
        from: root.ranges.gridRows.min; to: root.ranges.gridRows.max
        value: { void root.revision; return root.configuration.gridRows }
        onValueModified: root.configuration.gridRows = value
    }
    QQC2.ComboBox {
        id: iconSize
        Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Size:")
        model: [i18nd("dev.xarbit.appgrid", "Small"), i18nd("dev.xarbit.appgrid", "Medium"), i18nd("dev.xarbit.appgrid", "Large")]
        currentIndex: { void root.revision; return root.configuration.iconSize }
        onActivated: root.configuration.iconSize = currentIndex
    }
    QQC2.Label {
        Layout.fillWidth: true
        Layout.maximumWidth: Kirigami.Units.gridUnit * 22
        wrapMode: Text.WordWrap
        font: Kirigami.Theme.smallFont
        opacity: 0.7
        text: i18nd("dev.xarbit.appgrid",
            "Drives icon size plus the surrounding content density: search field, category buttons, and search results scale together. Control buttons stay fixed.")
    }
    QQC2.CheckBox {
        id: independentTextSize
        text: i18nd("dev.xarbit.appgrid", "Apply Size to app icons only")
        checked: { void root.revision; return root.configuration.independentTextSize }
        onToggled: root.configuration.independentTextSize = checked
        QQC2.ToolTip.text: i18nd("dev.xarbit.appgrid",
            "By default the Size setting scales the whole panel. Check this to make Size change only the app icons, leaving labels, secondary icons, and spacing at the default — e.g. Medium icons with the default font.")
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
        Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Show apps:")
        model: [i18ndc("dev.xarbit.appgrid", "@item:inlistbox how the apps show", "Flat"),
                i18ndc("dev.xarbit.appgrid", "@item:inlistbox how the apps show", "With Category Titles"),
                i18ndc("dev.xarbit.appgrid", "@item:inlistbox how the apps show", "In Category Folders")]
        currentIndex: { void root.revision; return root.configuration.categoryView }
        onActivated: root.configuration.categoryView = currentIndex
    }
    QQC2.ComboBox {
        id: sortMode
        objectName: "sortMode"
        Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Sort order:")
        // The flat grid's: the category views follow the menu editor's order.
        enabled: categoryView.currentIndex === Const.CategoryView.Flat
        model: [i18nd("dev.xarbit.appgrid", "Alphabetical"), i18nd("dev.xarbit.appgrid", "Most Used")]
        currentIndex: { void root.revision; return root.configuration.sortMode }
        onActivated: root.configuration.sortMode = currentIndex
    }
    QQC2.CheckBox {
        id: showCategoryBar
        objectName: "showCategoryBar"
        text: i18nd("dev.xarbit.appgrid", "Show category bar")
        checked: { void root.revision; return root.configuration.showCategoryBar }
        onToggled: root.configuration.showCategoryBar = checked
    }
    QQC2.ComboBox {
        id: categoryBarDisplay
        objectName: "categoryBarDisplay"
        Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Category tab style:")
        enabled: showCategoryBar.checked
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
        text: i18nd("dev.xarbit.appgrid", "Hide empty categories")
        enabled: showCategoryBar.checked
        checked: { void root.revision; return root.configuration.hideEmptyCategories }
        onToggled: root.configuration.hideEmptyCategories = checked
    }
    QQC2.CheckBox {
        id: openCategoryOnHover
        text: i18nd("dev.xarbit.appgrid", "Open categories on hover")
        enabled: showCategoryBar.checked
        checked: { void root.revision; return root.configuration.openCategoryOnHover }
        onToggled: root.configuration.openCategoryOnHover = checked
    }
}
