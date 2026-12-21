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
        property var openedPaths: []
        function openFile(path) { openedPaths = openedPaths.concat([path]) }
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

    // The built pages: each sits in its own Loader.
    function pages(v) {
        var out = []
        for (let i = 0; i < v.children.length; ++i) {
            if (v.children[i].item)
                out.push(v.children[i].item)
        }
        return out
    }

    function test_loadsAndShowsTheFileBrowser() {
        var v = make("files", "/")
        var built = pages(v)
        compare(built.length, 1, "only the file browser is built")
        var browser = built[0]
        verify(browser.hasOwnProperty("files"), "no file browser")
        verify(browser.visible)
        compare(browser.path, "/")
        v.destroy()
    }

    // Enter in "/" reaches the browser in its Loader.
    function test_enterOpensTheCurrentFile() {
        var v = make("files", "/")
        var opened = 0
        v.fileOpened.connect(() => opened++)
        lister.directoryListed("/", [{ name: "a.txt", path: "/a.txt", isDir: false, icon: "text-plain" }])
        lister.openedPaths = []
        v.activateFileCurrent()
        compare(lister.openedPaths, ["/a.txt"])
        compare(opened, 1)
        v.destroy()
    }

    // One page per prefix, not all five (review 2026-12-14, F17-DS).
    function test_onlyThePrefixPageIsBuilt() {
        var v = make("help", "")
        compare(pages(v).length, 1)
        v.mode = "hidden"
        compare(pages(v).length, 1)
        verify(pages(v)[0].hasOwnProperty("launchState"))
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

    // With the search field below the launcher's apps (#221) Down past the
    // end of a page goes back to it; above them Down stays.
    function test_downAtTheEndWithTheFieldBelow_data() {
        return [{ tag: "the files", mode: "files" }, { tag: "the info", mode: "info" }, { tag: "the help", mode: "help" }]
    }
    function test_downAtTheEndWithTheFieldBelow(data) {
        const v = make(data.mode, data.mode === "files" ? "/" : "")
        if (data.mode === "files")
            lister.directoryListed("/", [{ name: "a", path: "/a", isDir: false, icon: "" }, { name: "b", path: "/b", isDir: false, icon: "" }])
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
