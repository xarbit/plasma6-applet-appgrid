/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Borderless search field with icon at the top of the grid.
*/

import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.components as PlasmaComponents

import "../controllers"
import "../js/gridnav.js" as GridNav
import "../js/themecolors.js" as ThemeColors
import "../js/richtext.js" as RichText

RowLayout {
    id: searchBar

    property alias text: textField.text
    property alias field: textField
    // External gate for the clear button — caller can hide it while
    // the layout around the search field is still settling (so the X
    // doesn't appear to slide in from the right with the field).
    property bool clearButtonEnabled: true
    // Scaler applied to Kirigami.Theme.defaultFont.pointSize for the
    // search field. Caller derives it from icon size so the placeholder
    // stays in proportion with grid labels.
    required property real fontScale
    // Inline-completion suffix shown ghosted after the typed text (e.g. type
    // "t" → "erminal" greyed). Tab fills it in. Caller derives it from the
    // best matching search term; empty means no suggestion.
    property string completion: ""
    // The text the empty field shows, as the user set it (#212); empty: the
    // default.
    property string placeholder: ""
    // The search commands are there: the default placeholder names t:.
    property bool commandsShown: true
    // Without the category bar, the way to the favourites: a switch at the
    // field's end while nothing is typed - the clear button's place then.
    // Pressed, the favourites show; again, All. Where the launcher starts
    // on the favourites it is the way to All instead (switchToAll): All's
    // icon and name, pressed while All shows.
    property bool favoritesSwitch: false
    property bool favoritesActive: false
    property bool switchToAll: false
    signal favoritesToggled(bool active)

    SearchPlaceholder {
        id: placeholderRule
        own: searchBar.placeholder
        commands: searchBar.commandsShown
    }

    // Dimmed text colour shared by the placeholder and the completion ghost.
    readonly property color _dimTextColor: ThemeColors.tint(Kirigami.Theme.textColor, 0.4)

    // The ghost is placed after the text's left end, for text that grows to
    // the right from there. Right-to-left text grows the other way, and a
    // mirrored layout aligns any text right, so the ghost landed on the wrong
    // side or inside the text. Offer no completion there.
    readonly property bool _textGrowsRight: !RichText.isRightToLeft(textField.text)
                                            && textField.effectiveHorizontalAlignment === TextInput.AlignLeft

    // Append the ghosted suffix to the field and drop the suggestion.
    // Returns false when there's nothing to accept so Tab can fall through
    // - or nothing shown: typed past the field's end, the ghost has no
    // room, and what Tab would add is not seen.
    function acceptCompletion() {
        if (completion.length === 0 || !_textGrowsRight || ghostCompletion.width <= 0)
            return false
        textField.text = textField.text + completion
        textField.cursorPosition = textField.text.length
        return true
    }

    signal accepted()
    signal moveDown()
    signal moveUp()
    signal tabPressed()
    // Shift+Tab: into the header actions (the owner routes it).
    signal backtabPressed()
    // Ctrl+D and the menu key (or Shift+F10): the current result's actions.
    signal favoriteKeyPressed()
    signal menuKeyPressed()
    // There are results Page Up/Down, Home and End walk (the owner knows):
    // without, the keys are the text's.
    property bool navigatesResults: false
    signal pageUp()
    signal pageDown()
    signal home()
    signal end()
    signal altNumberPressed(int number)
    signal altLetterPressed(int key)

    // Empties the field and returns focus to it. Single entry point so the
    // clear button and the Escape shortcut stay in lock-step.
    function clear() {
        textField.text = ""
        textField.forceActiveFocus()
    }

    Layout.fillWidth: true
    spacing: Kirigami.Units.smallSpacing

    Kirigami.Icon {
        implicitWidth: Kirigami.Units.iconSizes.smallMedium + Kirigami.Units.smallSpacing
        implicitHeight: Kirigami.Units.iconSizes.smallMedium + Kirigami.Units.smallSpacing
        source: "search-symbolic"
        opacity: 0.5
    }

    PlasmaComponents.TextField {
        id: textField
        Layout.fillWidth: true
        placeholderText: placeholderRule.text
        font.pointSize: Kirigami.Theme.defaultFont.pointSize * 1.3 * searchBar.fontScale
        background: Item {}
        // Room for the clear button while it shows, so the text and the
        // ghost completion stop before it - on the side the button is: its
        // anchor mirrors right to left, a padding does not.
        readonly property real _clearRoom: clearButton.visible ? clearButton.width + Kirigami.Units.smallSpacing
                                         : favoritesButton.visible ? favoritesButton.width + Kirigami.Units.smallSpacing
                                         : Kirigami.Units.smallSpacing
        rightPadding: LayoutMirroring.enabled ? undefined : _clearRoom
        leftPadding: LayoutMirroring.enabled ? _clearRoom : undefined // undefined: the style's own
        color: Kirigami.Theme.textColor
        placeholderTextColor: searchBar._dimTextColor

        Keys.onReturnPressed: searchBar.accepted()
        Keys.onEnterPressed: searchBar.accepted()
        Keys.onDownPressed: searchBar.moveDown()
        Keys.onUpPressed: searchBar.moveUp()
        Keys.onTabPressed: {
            if (!searchBar.acceptCompletion())
                searchBar.tabPressed()
        }
        Keys.onBacktabPressed: searchBar.backtabPressed()
        Keys.onMenuPressed: searchBar.menuKeyPressed()

        // Width of the already-typed text, so the ghost suffix starts exactly
        // where the real text ends.
        TextMetrics {
            id: typedMetrics
            font: textField.font
            text: textField.text
        }

        // Ghosted inline completion. Only while the cursor sits at the end of
        // the text, so it never overlaps mid-string editing.
        Text {
            id: ghostCompletion
            anchors.verticalCenter: parent.verticalCenter
            // Round to whole pixels: advanceWidth grows by fractional amounts per
            // character, and an unrounded x makes the ghost shimmer/shake as the
            // text renderer snaps it differently each frame.
            x: Math.round(textField.leftPadding + typedMetrics.advanceWidth)
            width: Math.max(0, textField.width - textField.rightPadding - x)
            visible: searchBar.completion.length > 0 && searchBar._textGrowsRight
                     && textField.cursorPosition === textField.text.length
            text: searchBar.completion
            font: textField.font
            color: searchBar._dimTextColor
            elide: Text.ElideRight
            textFormat: Text.PlainText
        }
        Keys.onPressed: function(event) {
            // Page Up/Down, Home and End walk the results - only when there
            // are some and no modifier is held. Otherwise they are the
            // text's: Home and End move the cursor, Shift selects. Taken
            // always, the cursor never moved.
            const walk = searchBar.navigatesResults && event.modifiers === Qt.NoModifier
            switch (event.key) {
            case Qt.Key_PageUp:   if (walk) { searchBar.pageUp();   event.accepted = true } return
            case Qt.Key_PageDown: if (walk) { searchBar.pageDown(); event.accepted = true } return
            case Qt.Key_Home:     if (walk) { searchBar.home();     event.accepted = true } return
            case Qt.Key_End:      if (walk) { searchBar.end();      event.accepted = true } return
            // Right arrow accepts the ghost completion when the cursor is at the
            // end; otherwise it falls through to normal cursor movement.
            case Qt.Key_Right:
                if (textField.cursorPosition === textField.text.length
                        && searchBar.acceptCompletion())
                    event.accepted = true
                return
            }
            // Ctrl+D and Shift+F10: the current result's favourite toggle and
            // context menu (the menu key itself is onMenuPressed).
            if (event.key === Qt.Key_D && event.modifiers === Qt.ControlModifier) {
                searchBar.favoriteKeyPressed()
                event.accepted = true
                return
            }
            if (event.key === Qt.Key_F10 && event.modifiers === Qt.ShiftModifier) {
                searchBar.menuKeyPressed()
                event.accepted = true
                return
            }
            if (event.modifiers & Qt.AltModifier) {
                const num = event.key - Qt.Key_0
                if (num >= 1 && num <= 9) {
                    searchBar.altNumberPressed(num)
                    event.accepted = true
                } else if (GridNav.isLetterKey(event.key)) {
                    // A letter key of any cased script - by its code, as
                    // the text can be empty with Alt held; the bar decides
                    // whether it is a mnemonic.
                    searchBar.altLetterPressed(event.key)
                    event.accepted = true
                }
            }
        }

        // Said as the empty field reads - the user's own words (#212) or
        // the default: it searches more than applications.
        Accessible.name: placeholderRule.text
        Accessible.role: Accessible.EditableText
        Accessible.searchEdit: true

        PlasmaComponents.ToolButton {
            id: clearButton
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            visible: textField.text.length > 0 && searchBar.clearButtonEnabled
            icon.name: "edit-clear"
            icon.width: Kirigami.Units.iconSizes.small
            icon.height: Kirigami.Units.iconSizes.small
            onClicked: searchBar.clear()
            PlasmaComponents.ToolTip.text: i18nd("dev.xarbit.appgrid", "Clear search")
            PlasmaComponents.ToolTip.visible: hovered
            PlasmaComponents.ToolTip.delay: Kirigami.Units.toolTipDelay
            Accessible.name: i18nd("dev.xarbit.appgrid", "Clear search")
        }
        PlasmaComponents.ToolButton {
            id: favoritesButton
            objectName: "favoritesSwitch"
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            visible: searchBar.favoritesSwitch && textField.text.length === 0
            icon.name: searchBar.switchToAll ? "applications-all-symbolic" : "bookmarks-symbolic"
            // As large as the search icon at the other end: a tab, not
            // the clear button's small helper.
            icon.width: Kirigami.Units.iconSizes.smallMedium
            icon.height: Kirigami.Units.iconSizes.smallMedium
            // Pressed while what it leads to shows; the panel says which.
            checked: searchBar.switchToAll ? !searchBar.favoritesActive : searchBar.favoritesActive
            readonly property string _label: searchBar.switchToAll ? i18nd("dev.xarbit.appgrid", "All")
                                                                   : i18nd("dev.xarbit.appgrid", "Favorites")
            // Typing goes on in the field.
            focusPolicy: Qt.NoFocus
            onClicked: searchBar.favoritesToggled(!searchBar.favoritesActive)
            PlasmaComponents.ToolTip.text: _label
            PlasmaComponents.ToolTip.visible: hovered
            PlasmaComponents.ToolTip.delay: Kirigami.Units.toolTipDelay
            Accessible.name: _label
            Accessible.checkable: true
            Accessible.checked: checked
        }
    }
}
