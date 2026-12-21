/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The prefix switcher must load: the help and
    the terminal command lives inside it, so a load error takes them all
    out at once.
*/

import QtQuick
import QtTest
import org.kde.plasma.components as PlasmaComponents

TestCase {
    id: testCase
    name: "PrefixModeView"
    when: windowShown
    width: 400
    height: 400

    // The search field the pages hand typing back to.
    PlasmaComponents.TextField { id: field }

    function make(mode, argument) {
        var c = Qt.createComponent("../../package/contents/ui/views/PrefixModeView.qml")
        verify(c.status === Component.Ready, "PrefixModeView load error: " + c.errorString())
        var v = c.createObject(testCase.parent, {
            width: 400, height: 400, showScrollbars: false,
            searchField: field,
            mode: mode, argument: argument
        })
        verify(v !== null)
        return v
    }

    // The built pages: each sits in its own Loader.
    function pages(v) {
        var out = []
        for (let i = 0; i < v.children.length; ++i) {
            if (v.children[i].item)
                out.push(v.children[i].item)
        }
        return out
    }

    // One page per prefix, not all five (review 2026-12-14, F17-DS).
    function test_onlyThePrefixPageIsBuilt() {
        var v = make("help", "")
        compare(pages(v).length, 1)
        v.mode = "terminal"
        v.argument = "htop"
        compare(pages(v).length, 1)
        compare(pages(v)[0].argument, "htop")
        v.mode = ""
        compare(pages(v).length, 0)
        v.destroy()
    }

    // The ? page takes the keyboard: Down from the field goes in,
    // Up at the top (or typing) comes back (review 2026-12-13, F1-05).
    function test_helpTakesTheKeyboard() {
        var v = make("help", "")
        field.forceActiveFocus()
        verify(v.focusContent())
        verify(!field.activeFocus, "focus in the page")
        keyClick(Qt.Key_Up)
        verify(field.activeFocus, "Up at the top: back in the field")
        v.focusContent()
        field.text = "?"
        keyClick(Qt.Key_A)
        verify(field.activeFocus)
        compare(field.text, "?a", "typing goes on in the field")
        field.text = ""
        v.destroy()
    }

    // With the search field below the launcher's apps (#221) Down past the
    // end of a page goes back to it; above them Down stays.
    function test_downAtTheEndWithTheFieldBelow() {
        const v = make("help", "")
        const down = () => { for (let i = 0; i < 60 && !field.activeFocus; ++i) keyClick(Qt.Key_Down) }
        for (const below of [false, true]) {
            v.fieldBelow = below
            field.focus = false
            verify(v.focusContent())
            verify(!field.activeFocus)
            down()
            compare(field.activeFocus, below)
        }
        v.destroy()
    }

    // The keys are the page's: it shows that it has them.
    function test_theHelpPageShowsItsFocus() {
        const v = make("help", "")
        const frame = findChild(v, "focusFrame")
        verify(!frame.visible)
        v.focusContent()
        verify(frame.visible)
        field.forceActiveFocus()
        verify(!frame.visible)
        v.destroy()
    }
}
