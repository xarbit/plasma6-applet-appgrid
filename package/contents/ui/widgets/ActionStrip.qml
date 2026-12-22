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

import "../js/constants.js" as Const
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
    // One of the user's own commands started a program: the host closes as
    // after an app's launch, holding the focus for it (#237).
    signal launchTriggered()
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

    function _runCustom(entry) {
        if (!entry || !entry.command)
            return
        if (commandRunner) {
            if (entry.runInTerminal)
                commandRunner.runInTerminal(entry.command, actions.terminalShell)
            else
                commandRunner.runCommand(entry.command, actions.terminalShell)
        }
        actions.launchTriggered()
    }

    // Whether the settings action can do anything (a host with no way to open
    // settings sets this false to drop the action). Both shipped variants can.
    property bool canConfigure: true

    spacing: Kirigami.Units.smallSpacing

    required property bool showActionLabels
    // When labels are on, the overflow ⋮ button can still be kept icon-only.
    property bool hideMenuButtonLabel: false
    readonly property bool _menuLabelVisible: showActionLabels && !hideMenuButtonLabel
    // The stored order; see headeractions.js.
    required property list<string> headerActions
    // Update-checker handle; null on distro packages and in tests.
    required property var updateChecker
    // The session actions (SessionControl): which can run, and running one.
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
    readonly property var _availability: Object.assign({}, sessionActions.availability, {
        "updateCheck": !!updateChecker && updateChecker.enabled === true && updateChecker.hasUpdate === true,
        "settings": actions.canConfigure
    })

    function _run(id) {
        if (id === "updateCheck") {
            if (updateChecker)
                updateChecker.openReleasePage()
        } else if (id === "settings") {
            actions.configureRequested()
        } else {
            sessionActions.run(id)
        }
        actions.actionTriggered()
    }

    // How many buttons stand in the header: as many as fit in @p room, or
    // at most buttonsMax. The rest go into the menu.
    property bool buttonsAuto: true
    property int buttonsMax: 4
    property real room: 0
    // In a bar of its own, wider than the buttons: where they stand in it
    // (Const.Alignment), left and right as on the screen.
    property bool ownBar: false
    property int alignment: Const.Alignment.Left
    readonly property int _leading: LayoutMirroring.enabled ? Const.Alignment.Right : Const.Alignment.Left
    // Something of it shows.
    readonly property bool hasActions: _shown.length > 0
    // False for the settings' preview: nothing runs, takes the focus or
    // answers the pointer.
    property bool interactive: true

    // What is stored, and what of it shows now (headeractions.js).
    readonly property var stored: HeaderActions.state({
        headerActions: headerActions, customs: CustomHeaderActions.parse(customHeaderActions),
        auto: buttonsAuto, max: buttonsMax, universalBuild: !!updateChecker, available: _availability })
    readonly property var _shown: HeaderActions.shown(stored.rows, _availability)
    // Of the buttons as they are, hidden ones too: a hidden one keeps its
    // implicit width, so the count does not depend on itself.
    // By hand they squeeze the search field; a bar of their own has nothing
    // to squeeze, and the rest goes into the menu.
    readonly property int count: {
        if (!stored.auto && !ownBar)
            return stored.max
        const widths = []
        for (let i = 0; i < buttons.count; ++i)
            widths.push((buttons.itemAt(i) as StripButton)?.wanted ?? 0)
        // What is left of an own bar is an item or two of the row, each with
        // its spacing.
        const fillers = !ownBar ? 0 : alignment === Const.Alignment.Center ? 2 : 1
        const fits = HeaderActions.fitting(_shown, widths, spacing, menuButton.wanted, room - fillers * spacing)
        return stored.auto ? fits : Math.min(stored.max, fits)
    }
    readonly property var _split: HeaderActions.split(_shown, count)
    readonly property var barItems: _split.bar
    readonly property var menuItems: _split.menu
    // What the menu lists: { id, text, icon }.
    readonly property var menuEntries: menuItems.map(row => ({ id: row.id, text: _labelOf(row), icon: _iconOf(row) }))

    function _labelOf(row) { return row.custom ? CustomHeaderActions.displayLabel(row.custom) : _meta[row.id].label }
    function _iconOf(row) { return row.custom ? row.custom.icon : _meta[row.id].icon }
    function _trigger(row) {
        if (row.custom)
            _runCustom(row.custom)
        else
            _run(row.id)
    }
    // A label takes room from the other buttons, never from the search, and
    // past this it is cut off: a language's long word is one button's.
    readonly property real _widest: Kirigami.Units.gridUnit * 10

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

    component StripButton: PlasmaComponents.ToolButton {
        id: stripButton
        readonly property bool _stripKey: true
        // The width it takes, shown or not.
        property real wanted: implicitWidth
        // Set here, not left to the button's background, which gives it the
        // Plasma theme's margins: in the running launcher the buttons of the
        // Repeater came out without any, so more fitted there than the
        // settings' preview showed (owner, 2026-12-21). Now both measure the
        // same.
        topPadding: Kirigami.Units.smallSpacing
        leftPadding: Kirigami.Units.smallSpacing
        rightPadding: Kirigami.Units.smallSpacing
        bottomPadding: Kirigami.Units.smallSpacing
        Keys.onPressed: event => actions._keyNav(event, stripButton)
        Layout.alignment: Qt.AlignVCenter
        Layout.preferredWidth: wanted
        focusPolicy: actions.interactive ? Qt.StrongFocus : Qt.NoFocus
        hoverEnabled: actions.interactive
        Accessible.ignored: !actions.interactive
        PlasmaComponents.ToolTip.delay: Kirigami.Units.toolTipDelay
        Accessible.role: Accessible.Button
    }

    // What is left of the bar, before and after the buttons.
    Item {
        visible: actions.ownBar && actions.alignment !== actions._leading
        Layout.fillWidth: true
    }

    Repeater {
        id: buttons
        model: actions._shown
        delegate: StripButton {
            id: barButton
            required property var modelData
            readonly property bool isUpdate: modelData.id === "updateCheck"
            readonly property string _label: actions._labelOf(modelData)
            wanted: Math.min(implicitWidth, actions._widest)

            // By id: a delegate's modelData is a copy.
            visible: actions.barItems.some(row => row.id === modelData.id)
            icon.name: actions._iconOf(modelData)
            icon.color: isUpdate ? Kirigami.Theme.neutralTextColor : undefined
            // A label of the user's own is never markup (review 2026-12-21, Z1),
            // and its "&" no mnemonic marker (review 2026-12-22, F2D2).
            text: actions.showActionLabels ? MenuEntries.plain(RichText.neutralize(_label)) : ""
            display: actions.showActionLabels ? PlasmaComponents.AbstractButton.TextBesideIcon
                                              : PlasmaComponents.AbstractButton.IconOnly

            PlasmaComponents.ToolTip.text: barButton.isUpdate && actions.updateChecker
                ? i18nd("dev.xarbit.appgrid", "AppGrid %1 is available — click to view release notes",
                        RichText.neutralize(actions.updateChecker.latestVersion))
                : RichText.plainAsRich(barButton._label)
            // With labels only where one is cut off.
            PlasmaComponents.ToolTip.visible: hovered && (!actions.showActionLabels || barButton.isUpdate || implicitWidth > wanted)

            onClicked: {
                if (actions.interactive)
                    actions._trigger(modelData)
            }

            Accessible.name: barButton._label
        }
    }

    StripButton {
        id: menuButton
        visible: actions.menuItems.length > 0
        icon.name: actions.menuButtonIcon || HeaderActions.MENU_BUTTON_DEFAULT_ICON
        text: actions._menuLabelVisible ? i18nd("dev.xarbit.appgrid", "More") : ""
        display: actions._menuLabelVisible ? PlasmaComponents.AbstractButton.TextBesideIcon
                                           : PlasmaComponents.AbstractButton.IconOnly
        checked: overflow.opened

        PlasmaComponents.ToolTip.text: i18nd("dev.xarbit.appgrid", "More actions")
        PlasmaComponents.ToolTip.visible: !actions._menuLabelVisible && hovered
        Accessible.name: i18nd("dev.xarbit.appgrid", "More actions")

        onClicked: {
            if (actions.interactive)
                overflow.openBelow(MenuEntries.headerMenu(actions.menuEntries), menuButton, "overflow")
        }
    }

    Item {
        visible: actions.ownBar && (actions.alignment === actions._leading || actions.alignment === Const.Alignment.Center)
        Layout.fillWidth: true
    }

    ActionMenu {
        id: overflow
        onTriggered: (id, arg) => {
            const row = actions.menuItems.find(item => item.id === arg)
            if (row)
                actions._trigger(row)
        }
    }
}
