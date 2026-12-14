/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The prefix switcher must load: every prefix mode (/ and f:, h:, i:, the
    help and command views) lives inside it, so a load error takes them all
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

    QtObject {
        id: lister
        signal directoryListed(string path, var entries)
        function requestDirectoryListing(path) {}
    }

    // The search field the pages hand typing back to.
    PlasmaComponents.TextField { id: field }

    function make(mode, argument) {
        var c = Qt.createComponent("../../package/contents/ui/views/PrefixModeView.qml")
        verify(c.status === Component.Ready, "PrefixModeView load error: " + c.errorString())
        var v = c.createObject(testCase.parent, {
            width: 400, height: 400, showScrollbars: false,
            launchState: null, files: lister, sysInfoProvider: null, updateChecker: null, searchField: field,
            mode: mode, argument: argument
        })
        verify(v !== null)
        return v
    }

    function test_loadsAndShowsTheFileBrowser() {
        var v = make("files", "/")
        var browser = null
        for (let i = 0; i < v.children.length; ++i) {
            if (v.children[i].hasOwnProperty("files"))
                browser = v.children[i]
        }
        verify(browser !== null, "no file browser")
        verify(browser.visible)
        compare(browser.path, "/")
        v.destroy()
    }

    // The ? and i: pages take the keyboard: Down from the field goes in,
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

    function test_infoFocusesItsCopyButton() {
        var v = make("info", "")
        field.forceActiveFocus()
        tryVerify(() => v.focusContent() && !field.activeFocus)
        keyClick(Qt.Key_Up)
        verify(field.activeFocus)
        v.destroy()
    }
}
