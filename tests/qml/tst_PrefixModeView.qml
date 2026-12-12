/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The prefix switcher must load: every prefix mode (/ and f:, h:, i:, the
    help and command views) lives inside it, so a load error takes them all
    out at once.
*/

import QtQuick
import QtTest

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

    function make(mode, argument) {
        var c = Qt.createComponent("../../package/contents/ui/views/PrefixModeView.qml")
        verify(c.status === Component.Ready, "PrefixModeView load error: " + c.errorString())
        var v = c.createObject(testCase.parent, {
            width: 400, height: 400, showScrollbars: false,
            launchState: null, directoryLister: lister, sysInfoProvider: null, updateChecker: null,
            mode: mode, argument: argument
        })
        verify(v !== null)
        return v
    }

    function test_loadsAndShowsTheFileBrowser() {
        var v = make("files", "/")
        var browser = null
        for (var i = 0; i < v.children.length; ++i) {
            if (v.children[i].hasOwnProperty("directoryLister"))
                browser = v.children[i]
        }
        verify(browser !== null, "no file browser")
        verify(browser.visible)
        compare(browser.path, "/")
        v.destroy()
    }
}
