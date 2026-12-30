/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Header action strip. Renders the configurable header actions (power,
    session, update, keep open) driven by the headerActions config: bar
    actions inline in display order, the rest behind a single overflow menu
    that hides when empty. In a bar of their own, one can stand apart from
    the others - at the screen's left edge, in the middle, at the right
    edge (headerActionPositions).
    Placement/order/enablement come from headeractions.js; this file owns
    the per-action icon/label/availability/trigger registry.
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
    // of going back to the field.
    readonly property bool hasKeyFocus: {
        for (let item = actions.Window.activeFocusItem; item; item = item.parent) {
            if (item === actions)
                return true
        }
        return false
    }

    signal actionTriggered()
    // One of the user's own commands started a program, or the release page
    // opened: the host closes as after an app's launch, holding the focus
    // for it (#237).
    signal launchTriggered()
    // Emitted by the "settings" action; the host opens its settings surface.
    signal configureRequested()
    // Emitted by the "pin" action: the host keeps the launcher open, or
    // lets it close again.
    signal pinToggled()
    // The launcher is kept open (the pin pressed).
    property bool pinned: false
    // The pin is there, in the bar or the menu: without it nothing could
    // let the launcher go.
    readonly property bool pinShown: _shown.some(row => row.id === "pin")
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
    // Those apart from the others in a bar of their own; see
    // headeractions.js.
    property list<string> headerActionPositions: []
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
        "settings": { "icon": HeaderActions.iconFor("settings"), "label": i18nd("dev.xarbit.appgrid", "Settings") },
        "pin": { "icon": HeaderActions.iconFor("pin"), "label": i18ndc("dev.xarbit.appgrid", "@action:button keep the launcher open", "Keep Open") }
    })

    // Live availability per action id. A binding (not a function) so barItems /
    // menuItems re-evaluate when a session capability or the update state flips.
    readonly property var _availability: Object.assign({}, sessionActions.availability, {
        "updateCheck": !!updateChecker && updateChecker.enabled === true && updateChecker.hasUpdate === true,
        "settings": actions.canConfigure,
        "pin": true
    })

    function _run(id) {
        if (id === "updateCheck") {
            // The release page opens in the browser: as after a launch, kept
            // open while pinned.
            if (updateChecker)
                updateChecker.openReleasePage()
            actions.launchTriggered()
            return
        } else if (id === "settings") {
            actions.configureRequested()
        } else if (id === "pin") {
            // Kept open is the point: the launcher stays.
            actions.pinToggled()
            return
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
    // Something of it shows.
    readonly property bool hasActions: _shown.length > 0
    // False for the settings' preview: nothing runs, takes the focus or
    // answers the pointer.
    property bool interactive: true

    // What is stored, and what of it shows now (headeractions.js).
    readonly property var stored: HeaderActions.state({
        headerActions: headerActions, positions: headerActionPositions, customs: CustomHeaderActions.parse(customHeaderActions),
        auto: buttonsAuto, max: buttonsMax, universalBuild: !!updateChecker, available: _availability })
    // One apart from the others in a bar of their own never goes into the
    // menu (headeractions.js counts): it stands where it was put.
    readonly property var _shown: HeaderActions.shown(stored.rows, _availability)
        .map(row => ownBar && row.position ? Object.assign({}, row, { apart: true }) : row)
    // Of the buttons as they are, hidden ones too: a hidden one keeps its
    // implicit width, so the count does not depend on itself.
    // By hand they squeeze the search field; a bar of their own has nothing
    // to squeeze, and the rest goes into the menu.
    readonly property int count: {
        if (!stored.auto && !ownBar)
            return stored.max
        // With some apart in the middle and the others at a side, the other
        // side keeps the room the others take (_balance): theirs counts
        // twice. What the sides apart differ by is room too - they always
        // have their buttons. At most, so the bar never takes more than its
        // room.
        const doubled = ownBar && _places.center.length > 0 && (_groupLeading || _groupTrailing)
        const inGroup = row => _places.group.some(other => other.id === row.id)
        const widths = _shown.map(row => doubled && inGroup(row) ? 2 * _wantedOf(row.id) + spacing : _wantedOf(row.id))
        const middle = _groupPosition === HeaderActions.POSITION_CENTER || _places.center.length > 0
        const sides = !ownBar || !middle ? 0 : Math.abs(_width(_places[_leadingPosition]) - _width(_places[_trailingPosition]))
        // What is left of an own bar is two items of the row, each with its
        // spacing.
        const fillers = !ownBar ? 0 : 2
        const menu = doubled ? 2 * menuButton.wanted + spacing : menuButton.wanted
        const fits = HeaderActions.fitting(_shown, widths, spacing, menu, room - fillers * spacing - sides)
        return stored.auto ? fits : Math.min(stored.max, fits)
    }
    readonly property var _split: HeaderActions.split(_shown, count)
    readonly property var barItems: _split.bar
    // Those of them the number of buttons counts: not the update button,
    // not one apart (headeractions.js counts).
    readonly property var countedItems: barItems.filter(HeaderActions.counts)
    readonly property var menuItems: _split.menu
    // What the menu lists: { id, text, icon, checkable, checked }.
    readonly property var menuEntries: menuItems.map(row => ({ id: row.id, text: _labelOf(row), icon: _iconOf(row),
                                                              checkable: row.id === "pin", checked: row.id === "pin" && actions.pinned }))
    // The buttons by where they stand (headeractions.js byPosition), in
    // the layout's order - mirrored right to left, so the screen's left is
    // its trailing edge there: [apart at the leading edge] [the others, if
    // there] [middle: the others, if there; apart in the middle] [the
    // others, if at the trailing edge] [apart at the trailing edge]. The
    // fillers between them keep the middle in the middle.
    readonly property var _places: HeaderActions.byPosition(_shown, ownBar)
    readonly property string _leadingPosition: LayoutMirroring.enabled ? HeaderActions.POSITION_RIGHT : HeaderActions.POSITION_LEFT
    readonly property string _trailingPosition: LayoutMirroring.enabled ? HeaderActions.POSITION_LEFT : HeaderActions.POSITION_RIGHT
    // Where the others stand: the bar's alignment as a position.
    readonly property string _groupPosition: !ownBar ? _leadingPosition
        : alignment === Const.Alignment.Center ? HeaderActions.POSITION_CENTER
        : alignment === Const.Alignment.Right ? HeaderActions.POSITION_RIGHT : HeaderActions.POSITION_LEFT
    readonly property bool _groupLeading: _groupPosition === _leadingPosition
    readonly property bool _groupTrailing: _groupPosition === _trailingPosition
    // The middle stands in the middle of the bar, not of what the sides
    // leave: the narrower side gets what the wider one has more, of what
    // shows in the bar. Positive: the trailing side is the wider one.
    readonly property real _balance: {
        // Nothing in the middle: nothing to keep there.
        if (!ownBar || (_groupPosition !== HeaderActions.POSITION_CENTER && _places.center.length === 0))
            return 0
        // Those apart always have their buttons; of the others, what shows.
        const inBar = _places.group.filter(row => barItems.some(other => other.id === row.id))
        const group = _width(inBar) + (menuItems.length > 0 ? menuButton.wanted + spacing : 0)
        return _width(_places[_trailingPosition]) + (_groupTrailing ? group : 0)
             - _width(_places[_leadingPosition]) - (_groupLeading ? group : 0)
    }
    function _width(rows) {
        return rows.reduce((sum, row, i) => sum + _wantedOf(row.id) + (i > 0 ? spacing : 0), 0)
    }
    // The width a row's button takes, shown or not.
    function _wantedOf(id) {
        for (const repeater of [leadingButtons, middleBeforeButtons, groupButtons, middleButtons, trailingButtons]) {
            for (let i = 0; i < repeater.count; ++i) {
                const button = repeater.itemAt(i) as BarButton
                if (button && button.modelData.id === id)
                    return button.wanted
            }
        }
        return 0
    }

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

    // The keyboard route in: Shift+Tab from the search field (Tab is the
    // field's, for completion and the results). Inside, Tab / Shift+Tab and
    // the arrows walk the buttons.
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
        // right, so Left is forward there. Tab is the focus order either
        // way.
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

    // One action's button.
    component BarButton: StripButton {
        id: barButton
        required property var modelData
        readonly property bool isUpdate: modelData.id === "updateCheck"
        readonly property bool isPin: modelData.id === "pin"
        readonly property string _label: actions._labelOf(modelData)
        wanted: Math.min(implicitWidth, actions._widest)

        // By id: a delegate's modelData is a copy.
        visible: actions.barItems.some(row => row.id === modelData.id)
        icon.name: actions._iconOf(modelData)
        icon.color: isUpdate ? Kirigami.Theme.neutralTextColor : undefined
        // A label of the user's own is never markup, and its "&" no
        // mnemonic marker.
        text: actions.showActionLabels ? MenuEntries.plain(RichText.neutralize(_label)) : ""
        display: actions.showActionLabels ? PlasmaComponents.AbstractButton.TextBesideIcon
                                          : PlasmaComponents.AbstractButton.IconOnly
        // The pin shows that it is pressed, as KRunner's. Clicked, it leaves
        // the focus where it was: the launcher stays, and typing goes on in
        // the search field.
        checked: isPin && actions.pinned
        focusPolicy: !actions.interactive ? Qt.NoFocus : isPin ? Qt.TabFocus : Qt.StrongFocus
        Accessible.checkable: isPin
        Accessible.checked: checked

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

    // Apart at the bar's leading edge.
    Repeater {
        id: leadingButtons
        model: actions._places[actions._leadingPosition]
        delegate: BarButton {}
    }
    // What the leading side has less (_balance); the item's own spacing is
    // part of it.
    Item {
        visible: actions._balance > actions.spacing
        Layout.preferredWidth: actions._balance - actions.spacing
    }
    // Before the middle, unless the others stand at the leading edge.
    Item {
        visible: actions.ownBar && !actions._groupLeading
        Layout.fillWidth: true
    }
    // Apart in the middle, where the others stand at the trailing edge:
    // before them.
    Repeater {
        id: middleBeforeButtons
        model: actions._groupTrailing ? actions._places.center : []
        delegate: BarButton {}
    }
    // Between the middle and the others at the trailing edge.
    Item {
        visible: actions.ownBar && actions._groupTrailing
        Layout.fillWidth: true
    }

    // The others, and the menu with them.
    Repeater {
        id: groupButtons
        model: actions._places.group
        delegate: BarButton {}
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

    // Between the others at the leading edge and the middle.
    Item {
        visible: actions.ownBar && actions._groupLeading
        Layout.fillWidth: true
    }
    // Apart in the middle, after the others unless they stand at the
    // trailing edge.
    Repeater {
        id: middleButtons
        model: actions._groupTrailing ? [] : actions._places.center
        delegate: BarButton {}
    }
    // After the middle, unless the others stand at the trailing edge.
    Item {
        visible: actions.ownBar && !actions._groupTrailing
        Layout.fillWidth: true
    }
    // What the trailing side has less.
    Item {
        visible: -actions._balance > actions.spacing
        Layout.preferredWidth: -actions._balance - actions.spacing
    }
    // Apart at the bar's trailing edge.
    Repeater {
        id: trailingButtons
        model: actions._places[actions._trailingPosition]
        delegate: BarButton {}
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
