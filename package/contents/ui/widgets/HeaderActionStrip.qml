/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Header action strip. Renders the configurable header actions (power,
    session, update) driven by the headerActions config: bar actions inline
    in display order, the rest behind a single overflow menu that hides when
    empty. Placement/order/enablement come from headeractions.js; this file
    owns the per-action icon/label/availability/trigger registry.
*/

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.components as PlasmaComponents

import "../js/richtext.js" as RichText
import "../js/headeractions.js" as HeaderActions
import "../js/customheaderactions.js" as CustomHeaderActions
import "../js/menuentries.js" as MenuEntries

RowLayout {
    id: actions

    // A button of the strip holds the keyboard focus. Not `activeFocus`: a
    // RowLayout is no FocusScope, so its own stays false while a child has
    // the focus - and Escape on a header button closed the launcher instead
    // of going back to the field (review 2026-12-14, F11-DS).
    readonly property bool hasKeyFocus: {
        for (let item = actions.Window.activeFocusItem; item; item = item.parent) {
            if (item === actions)
                return true
        }
        return false
    }

    signal actionTriggered()
    // Emitted by the "settings" action; the host opens its settings surface.
    signal configureRequested()
    // Keyboard focus leaves the strip (Escape, or Tab past either end): the
    // owner puts it back in the search field.
    signal leaveRequested()
    function closeMenus() { overflow.close() }

    // User-defined custom actions (#196): the config's list of action records
    // (one KConfig group each on disk, [CustomHeaderActions][<id>]); placed
    // here so the host only forwards config + a runner.
    property var customHeaderActions: []
    // Bridge exposing runCommand(cmd, shell) / runInTerminal(cmd, shell); null in
    // tests, in which case custom actions render but do nothing on click.
    property var commandRunner: null
    // Shell passed to the runner, mirroring the t: prefix (cfg.terminalShell).
    property string terminalShell: ""
    // Freedesktop icon for the overflow (⋮) menu button; empty → default (#190).
    property string menuButtonIcon: ""

    readonly property var _customLayout: CustomHeaderActions.renderLayout(customHeaderActions)
    readonly property var customBarItems: _customLayout.bar
    readonly property var customMenuItems: _customLayout.menu

    function _runCustom(entry) {
        if (!entry || !entry.command)
            return
        if (commandRunner) {
            if (entry.runInTerminal)
                commandRunner.runInTerminal(entry.command, actions.terminalShell)
            else
                commandRunner.runCommand(entry.command, actions.terminalShell)
        }
        actions.actionTriggered()
    }

    // Whether the settings action can do anything (a host with no way to open
    // settings sets this false to drop the action). Both shipped variants can.
    property bool canConfigure: true

    spacing: Kirigami.Units.smallSpacing

    required property bool showActionLabels
    // When labels are on, the overflow ⋮ button can still be kept icon-only.
    property bool hideMenuButtonLabel: false
    readonly property bool _menuLabelVisible: showActionLabels && !hideMenuButtonLabel
    // Ordered "id:placement" tokens; see headeractions.js.
    required property list<string> headerActions
    // Update-checker handle; null on distro packages and in tests.
    required property var updateChecker
    // Bridge to Plasma's session/power SPI — see SessionActions.qml.
    required property var sessionActions

    // Per-action presentation. Trigger + availability live in the functions
    // below since they depend on the live session/update state.
    readonly property var _meta: ({
        "updateCheck": { "icon": HeaderActions.iconFor("updateCheck"), "label": i18nd("dev.xarbit.appgrid", "Update available") },
        "sleep": { "icon": HeaderActions.iconFor("sleep"), "label": i18nd("dev.xarbit.appgrid", "Sleep") },
        "hibernate": { "icon": HeaderActions.iconFor("hibernate"), "label": i18nd("dev.xarbit.appgrid", "Hibernate") },
        "restart": { "icon": HeaderActions.iconFor("restart"), "label": i18nd("dev.xarbit.appgrid", "Restart") },
        "shutdown": { "icon": HeaderActions.iconFor("shutdown"), "label": i18nd("dev.xarbit.appgrid", "Shut Down") },
        "lock": { "icon": HeaderActions.iconFor("lock"), "label": i18nd("dev.xarbit.appgrid", "Lock") },
        "logout": { "icon": HeaderActions.iconFor("logout"), "label": i18nd("dev.xarbit.appgrid", "Log Out") },
        "switchuser": { "icon": HeaderActions.iconFor("switchuser"), "label": i18nd("dev.xarbit.appgrid", "Switch User") },
        "settings": { "icon": HeaderActions.iconFor("settings"), "label": i18nd("dev.xarbit.appgrid", "Settings") }
    })

    // Live availability per action id. A binding (not a function) so barItems /
    // menuItems re-evaluate when a session capability or the update state flips.
    readonly property var _availability: ({
        "updateCheck": !!updateChecker && updateChecker.enabled === true && updateChecker.hasUpdate === true,
        "sleep": sessionActions.canSuspend,
        "hibernate": sessionActions.canHibernate,
        "restart": sessionActions.canReboot,
        "shutdown": sessionActions.canShutdown,
        "lock": sessionActions.canLock,
        "logout": sessionActions.canLogout,
        "switchuser": sessionActions.canSwitchUser,
        "settings": actions.canConfigure
    })

    function _run(id) {
        switch (id) {
        case "updateCheck": if (updateChecker) updateChecker.openReleasePage(); break
        case "sleep":      sessionActions.suspend(); break
        case "hibernate":  sessionActions.hibernate(); break
        case "restart":    sessionActions.reboot(); break
        case "shutdown":   sessionActions.shutdown(); break
        case "lock":       sessionActions.lock(); break
        case "logout":     sessionActions.logout(); break
        case "switchuser": sessionActions.switchUser(); break
        case "settings":   actions.configureRequested(); break
        }
        actions.actionTriggered()
    }

    readonly property var _layout: HeaderActions.layout(headerActions, !!updateChecker, _availability)
    readonly property var barItems: _layout.bar
    readonly property var menuItems: _layout.menu

    // The keyboard route in: Shift+Tab from the search field (review
    // 2026-12-13, F1-03 - Tab is the field's, for completion and the results).
    // Inside, Tab / Shift+Tab and the arrows walk the buttons.
    function focusFirst() {
        const buttons = _keyButtons()
        if (buttons.length === 0)
            return false
        buttons[0].forceActiveFocus(Qt.BacktabFocusReason)
        return true
    }
    function _keyButtons() {
        const out = []
        for (let i = 0; i < children.length; ++i) {
            const c = children[i]
            if (c.visible && c._stripKey === true)
                out.push(c)
        }
        return out
    }
    function _keyNav(event, button) {
        // The arrows go by screen: right to left the buttons run from the
        // right, so Left is forward there (review 2026-12-15, F22-SO). Tab
        // is the focus order either way.
        const ahead = LayoutMirroring.enabled ? Qt.Key_Left : Qt.Key_Right
        const back = LayoutMirroring.enabled ? Qt.Key_Right : Qt.Key_Left
        let step = 0
        if (event.key === Qt.Key_Tab || event.key === ahead)
            step = 1
        else if (event.key === Qt.Key_Backtab || event.key === back)
            step = -1
        else if (event.key === Qt.Key_Escape) {
            event.accepted = true
            leaveRequested()
            return
        } else
            return
        event.accepted = true
        const buttons = _keyButtons()
        const next = buttons.indexOf(button) + step
        if (next < 0 || next >= buttons.length)
            leaveRequested()
        else
            buttons[next].forceActiveFocus(step > 0 ? Qt.TabFocusReason : Qt.BacktabFocusReason)
    }

    Repeater {
        model: actions.barItems
        delegate: PlasmaComponents.ToolButton {
            id: barButton
            readonly property bool _stripKey: true
            Keys.onPressed: event => actions._keyNav(event, barButton)
            required property string modelData
            readonly property bool isUpdate: modelData === "updateCheck"

            Layout.alignment: Qt.AlignVCenter
            icon.name: actions._meta[modelData].icon
            icon.color: isUpdate ? Kirigami.Theme.neutralTextColor : undefined
            text: actions.showActionLabels ? actions._meta[modelData].label : ""
            display: actions.showActionLabels ? PlasmaComponents.AbstractButton.TextBesideIcon
                                              : PlasmaComponents.AbstractButton.IconOnly

            PlasmaComponents.ToolTip.text: barButton.isUpdate && actions.updateChecker
                ? i18nd("dev.xarbit.appgrid", "AppGrid %1 is available — click to view release notes",
                        RichText.neutralize(actions.updateChecker.latestVersion))
                : actions._meta[modelData].label
            PlasmaComponents.ToolTip.visible: hovered && (!actions.showActionLabels || barButton.isUpdate)
            PlasmaComponents.ToolTip.delay: Kirigami.Units.toolTipDelay

            onClicked: actions._run(modelData)

            Accessible.name: actions._meta[modelData].label
            Accessible.role: Accessible.Button
        }
    }

    // Custom user actions placed on the bar, after the built-ins (#196).
    Repeater {
        model: actions.customBarItems
        delegate: PlasmaComponents.ToolButton {
            id: customBarButton
            readonly property bool _stripKey: true
            Keys.onPressed: event => actions._keyNav(event, customBarButton)
            required property var modelData
            readonly property string _label: CustomHeaderActions.displayLabel(modelData)

            Layout.alignment: Qt.AlignVCenter
            icon.name: modelData.icon
            text: actions.showActionLabels ? _label : ""
            display: actions.showActionLabels ? PlasmaComponents.AbstractButton.TextBesideIcon
                                              : PlasmaComponents.AbstractButton.IconOnly

            PlasmaComponents.ToolTip.text: customBarButton._label
            PlasmaComponents.ToolTip.visible: hovered && !actions.showActionLabels
            PlasmaComponents.ToolTip.delay: Kirigami.Units.toolTipDelay

            onClicked: actions._runCustom(modelData)

            Accessible.name: customBarButton._label
            Accessible.role: Accessible.Button
        }
    }

    PlasmaComponents.ToolButton {
        id: menuButton
        readonly property bool _stripKey: true
        Keys.onPressed: event => actions._keyNav(event, menuButton)
        visible: actions.menuItems.length > 0 || actions.customMenuItems.length > 0
        Layout.alignment: Qt.AlignVCenter
        icon.name: actions.menuButtonIcon || HeaderActions.MENU_BUTTON_DEFAULT_ICON
        text: actions._menuLabelVisible ? i18nd("dev.xarbit.appgrid", "More") : ""
        display: actions._menuLabelVisible ? PlasmaComponents.AbstractButton.TextBesideIcon
                                           : PlasmaComponents.AbstractButton.IconOnly
        checked: overflow.opened

        PlasmaComponents.ToolTip.text: i18nd("dev.xarbit.appgrid", "More actions")
        PlasmaComponents.ToolTip.visible: !actions._menuLabelVisible && hovered
        PlasmaComponents.ToolTip.delay: Kirigami.Units.toolTipDelay
        Accessible.name: i18nd("dev.xarbit.appgrid", "More actions")
        Accessible.role: Accessible.Button

        onClicked: overflow.openBelow(MenuEntries.headerMenu({
            builtIn: actions.menuItems.map(id => ({ id: id, text: actions._meta[id].label, icon: actions._meta[id].icon })),
            custom: actions.customMenuItems.map(entry => ({ text: CustomHeaderActions.displayLabel(entry), icon: entry.icon }))
        }), menuButton, "overflow")
    }

    ActionMenu {
        id: overflow
        onTriggered: (id, arg) => {
            if (id === "builtIn")
                actions._run(arg)
            else
                actions._runCustom(actions.customMenuItems[arg])
        }
    }
}
