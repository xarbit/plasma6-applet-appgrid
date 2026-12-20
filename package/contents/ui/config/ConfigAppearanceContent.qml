/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Plasmoid-free body of the Appearance settings page: how the launcher
    looks and moves. What goes where is the Layout page's. Hosts inject
    `configuration` (read/write) and place this FormLayout inside their own
    scrollable page. Value bindings depend on `revision` so a host can force a
    re-read after revert / load-defaults.
*/

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

import org.kde.kcmutils as KCM
import org.kde.kirigami as Kirigami

import "../js/constants.js" as Const

Kirigami.FormLayout {
    id: root

    // -- Injected context --------------------------------------------------
    property var configuration
    property int revision: 0

    // -- Grid --

    Item {
        Kirigami.FormData.isSection: true
        Kirigami.FormData.label: i18ndc("dev.xarbit.appgrid", "@title:group", "Grid")
    }

    QQC2.CheckBox {
        id: showDividers
        text: i18nd("dev.xarbit.appgrid", "Show divider lines")
        checked: { void root.revision; return root.configuration.showDividers }
        onToggled: root.configuration.showDividers = checked
    }
    // The categories' titles in the sections stay: they are what the view
    // shows.
    QQC2.CheckBox {
        id: showSectionTitles
        objectName: "showSectionTitles"
        text: i18nd("dev.xarbit.appgrid", "Show section titles (Recently Used, All Apps)")
        checked: { void root.revision; return root.configuration.showSectionTitles }
        onToggled: root.configuration.showSectionTitles = checked
    }
    QQC2.CheckBox {
        id: showScrollbars
        text: i18nd("dev.xarbit.appgrid", "Show scrollbars")
        checked: { void root.revision; return root.configuration.showScrollbars }
        onToggled: root.configuration.showScrollbars = checked
    }
    QQC2.CheckBox {
        id: showTooltips
        text: i18nd("dev.xarbit.appgrid", "Show tooltips on app icons")
        checked: { void root.revision; return root.configuration.showTooltips }
        onToggled: root.configuration.showTooltips = checked
        QQC2.ToolTip.text: i18nd("dev.xarbit.appgrid",
            "Hover-tooltips on grid + recents + by-category app icons. Other tooltips (header actions, More options, settings) are always shown — Qt/KDE has no system-wide tooltip toggle to follow.")
        QQC2.ToolTip.visible: hovered
        QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
    }
    QQC2.CheckBox {
        id: showNewAppBadge
        text: i18nd("dev.xarbit.appgrid", "Show new app badge")
        checked: { void root.revision; return root.configuration.showNewAppBadge }
        onToggled: root.configuration.showNewAppBadge = checked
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
    // -- Animations --

    Item {
        Kirigami.FormData.isSection: true
        Kirigami.FormData.label: i18ndc("dev.xarbit.appgrid", "@title:group", "Animations")
    }

    QQC2.ComboBox {
        id: hoverAnimation
        objectName: "hoverAnimation"
        Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Icon hover:")
        // By value, not by place in the list (review 2026-12-15, F19-SO).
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
    // Plasma's speed scales them (within bounds) - this keeps AppGrid's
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
