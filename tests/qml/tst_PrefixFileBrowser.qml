/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The file browser lists asynchronously: one request after typing pauses,
    only while it is shown, and an answer for a path typed past is dropped.
*/

import QtQuick
import QtTest
import org.kde.plasma.components as PlasmaComponents

TestCase {
    id: testCase
    name: "PrefixFileBrowser"
    when: windowShown
    width: 400
    height: 400

    QtObject {
        id: lister
        property var requests: []
        property var opened: []
        signal directoryListed(string path, var entries)
        function requestDirectoryListing(path) {
            lister.requests = lister.requests.concat([path])
        }
        function openFile(path) {
            lister.opened = lister.opened.concat([path])
        }
    }

    function entry(name) {
        return { name: name, path: "/d/" + name, isDir: false, icon: "text-plain" }
    }

    function make(props) {
        var c = Qt.createComponent("../../package/contents/ui/prefix/PrefixFileBrowser.qml")
        verify(c.status === Component.Ready, "PrefixFileBrowser load error: " + c.errorString())
        var p = Object.assign({ width: 400, height: 400, files: lister, listingDelay: 20 }, props || {})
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

    // A file opens through the files service (KIO), by its path - not with
    // Qt.openUrlExternally (review 2026-12-13, F11-GLM).
    function test_aFileOpensThroughTheService() {
        var b = make()
        lister.opened = []
        b.path = "/d/"
        tryCompare(lister, "requests", ["/d/"])
        lister.directoryListed("/d/", [entry("a #1.txt")])
        b.activateCurrent()
        compare(lister.opened, ["/d/a #1.txt"])
        b.destroy()
        lister.requests = []
    }

    // A tap opens the row tapped, not the one that was current: a touch has
    // no hover to move the current row first (review 2026-12-14, F13-DS).
    // Up at the top of the list hands focus back to the search field, as on
    // the other prefix pages; the only way out by keys was to type (review
    // 2026-12-15, F13-SO).
    PlasmaComponents.TextField { id: field }
    function test_upAtTheTopGoesBackToTheField() {
        const b = make({ searchField: field })
        b.path = "/d/"
        tryCompare(lister, "requests", ["/d/"])
        lister.directoryListed("/d/", [entry("a.txt"), entry("b.txt")])
        const list = findChild(b, "fileList")
        tryCompare(list, "count", 2)
        list.forceActiveFocus()
        list.currentIndex = 1
        keyClick(Qt.Key_Up)
        compare(list.currentIndex, 0, "up a row")
        keyClick(Qt.Key_Up)
        verify(field.activeFocus, "back to the field")
        b.destroy()
    }

    function test_aTapOpensTheRowTapped() {
        var b = make()
        var list = findChild(b, "fileList")
        lister.opened = []
        b.path = "/d/"
        tryCompare(lister, "requests", ["/d/"])
        lister.directoryListed("/d/", [entry("first.txt"), entry("second.txt")])
        tryVerify(() => list.itemAtIndex(1) !== null)
        list.currentIndex = 0
        const row = list.itemAtIndex(1)
        const mouse = findChild(row, "rowMouse")
        verify(mouse, "the row's mouse area")
        mouse.clicked(null)
        compare(lister.opened, ["/d/second.txt"])
        b.destroy()
        lister.requests = []
    }

    // Each row names itself for a screen reader (review 2026-12-13, F1-06).
    function test_rowsHaveAccessibleNames() {
        var b = make()
        var list = findChild(b, "fileList")
        b.path = "/d/"
        tryCompare(lister, "requests", ["/d/"])
        lister.directoryListed("/d/", [entry("notes.txt")])
        tryVerify(() => list.itemAtIndex(0) !== null)
        compare(list.itemAtIndex(0).Accessible.name, "notes.txt")
        b.destroy()
        lister.requests = []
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

    // With the real C++ lister (not a stub): "/" lists the root.
    function test_realListerListsTheRoot() {
        var c = Qt.createComponent("../../package/contents/ui/prefix/PrefixFileBrowser.qml")
        verify(c.status === Component.Ready, c.errorString())
        var b = c.createObject(testCase.parent, { width: 400, height: 400, files: realSystemActions, listingDelay: 20 })
        b.path = "/"
        var list = findChild(b, "fileList")
        tryVerify(function() { return list.count > 3 }, 5000, "root listed " + list.count + " entries")
        b.destroy()
    }
}
