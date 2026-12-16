/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The file browser lists asynchronously: one request after typing pauses,
    only while it is shown, and an answer for a path typed past is dropped.
*/

import QtQuick
import QtTest

TestCase {
    id: testCase
    name: "PrefixFileBrowser"
    when: windowShown
    width: 400
    height: 400

    QtObject {
        id: lister
        property var requests: []
        signal directoryListed(string path, var entries)
        function requestDirectoryListing(path) {
            lister.requests = lister.requests.concat([path])
        }
    }

    function entry(name) {
        return { name: name, path: "/d/" + name, isDir: false, icon: "text-plain" }
    }

    function make(props) {
        var c = Qt.createComponent("../../package/contents/ui/prefix/PrefixFileBrowser.qml")
        verify(c.status === Component.Ready, "PrefixFileBrowser load error: " + c.errorString())
        var p = Object.assign({ width: 400, height: 400, directoryLister: lister, listingDelay: 20 }, props || {})
        // TestCase itself is not visible; its parent, the window root, is.
        var b = c.createObject(testCase.parent, p)
        verify(b !== null)
        return b
    }

    function cleanup() {
        lister.requests = []
    }

    function test_typingSendsOneRequestAfterAPause() {
        var b = make()
        b.path = "/d/a"
        b.path = "/d/ab"
        b.path = "/d/abc"
        tryCompare(lister, "requests", ["/d/abc"])
        b.destroy()
    }

    function test_staleAnswerIsDropped() {
        var b = make()
        var list = findChild(b, "fileList")
        b.path = "/d/new"
        tryCompare(lister, "requests", ["/d/new"])
        lister.directoryListed("/d/old", [entry("stale")])
        compare(list.count, 0, "an answer for an older path is ignored")
        lister.directoryListed("/d/new", [entry("x.txt"), entry("y.txt")])
        compare(list.count, 2)
        compare(list.currentIndex, 0)
        b.destroy()
    }

    function test_hiddenBrowserDoesNotList() {
        var b = make()
        b.visible = false
        b.path = "ls -la"   // another prefix mode's argument
        wait(60)
        compare(lister.requests.length, 0, "nothing listed while hidden")
        b.visible = true
        tryCompare(lister, "requests", ["ls -la"])
        b.destroy()
    }

    // A listed directory is drawn: the list has a size. With a sibling
    // beside the ListView the ScrollView wrapped it and it stayed 0x0.
    function test_listedEntriesAreDrawn() {
        var b = make()
        var list = findChild(b, "fileList")
        b.path = "/d"
        tryCompare(lister, "requests", ["/d"])
        lister.directoryListed("/d", [entry("one"), entry("two")])
        tryCompare(list, "count", 2)
        verify(list.width > 0 && list.height > 0, "file list has no size: " + list.width + "x" + list.height)
        b.destroy()
    }

    // A key typed in the list goes into the search field at its caret.
    TextInput { id: fieldStub }
    function test_typingInsertsAtTheCaret() {
        fieldStub.text = "/usr/bn"
        fieldStub.cursorPosition = 6
        var b = make({ searchField: fieldStub })
        var list = findChild(b, "fileList")
        list.forceActiveFocus()
        keyClick("i")
        compare(fieldStub.text, "/usr/bin")
        b.destroy()
    }

    // Backspace deletes there too, before the caret, as in the field: it
    // took the last character wherever the caret was (review 2026-12-15,
    // E3-SO).
    function test_backspaceDeletesAtTheCaret() {
        fieldStub.text = "/usr/bin"
        fieldStub.cursorPosition = 4
        var b = make({ searchField: fieldStub })
        var list = findChild(b, "fileList")
        list.forceActiveFocus()
        keyClick(Qt.Key_Backspace)
        compare(fieldStub.text, "/us/bin")
        compare(fieldStub.cursorPosition, 3)
        b.destroy()
    }
}
