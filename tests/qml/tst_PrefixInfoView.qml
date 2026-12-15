/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The info view's "Check for updates" button answers every press: checking,
    then up to date or failed (review 2026-12-13, D12-DS).
*/

import QtQuick
import QtTest

TestCase {
    id: testCase
    name: "PrefixInfoView"
    when: windowShown
    width: 400
    height: 600

    QtObject {
        id: checker
        property bool hasUpdate: false
        property string latestVersion: ""
        property int checks: 0
        signal checkFinished(bool ok)
        function checkNow() { checks++ }
        function openReleasePage() {}
    }

    function make() {
        var c = Qt.createComponent("../../package/contents/ui/prefix/PrefixInfoView.qml")
        verify(c.status === Component.Ready, "PrefixInfoView load error: " + c.errorString())
        var v = c.createObject(testCase, {
            width: 400, height: 600, showScrollbars: false,
            sysInfoProvider: () => ({ appgridVersion: "2.0.0" }),
            updateChecker: checker
        })
        verify(v !== null)
        return v
    }

    function findButton(item) {
        if (item.hasOwnProperty("answer") && item.hasOwnProperty("checked"))
            return item
        for (let i = 0; i < item.children.length; ++i) {
            let found = findButton(item.children[i])
            if (found)
                return found
        }
        if (item.contentItem && item.contentItem !== item) {
            let inContent = findButton(item.contentItem)
            if (inContent)
                return inContent
        }
        return null
    }

    function test_aPressAlwaysAnswers() {
        checker.checks = 0
        var v = make()
        var button = findButton(v)
        verify(button !== null, "the check button")
        compare(button.text, "Check for updates")

        button.clicked()
        compare(checker.checks, 1)
        compare(button.text, "Checking…")
        button.clicked() // a second press while checking asks nothing more
        compare(checker.checks, 1)

        checker.checkFinished(true)
        compare(button.text, "AppGrid is up to date")

        button.answer = ""
        button.clicked()
        checker.checkFinished(false)
        compare(button.text, "Could not check for updates")
        v.destroy()
    }

    // A check the launcher ran by itself does not put an answer on the button.
    function test_aBackgroundCheckChangesNothing() {
        var v = make()
        var button = findButton(v)
        checker.checkFinished(true)
        compare(button.text, "Check for updates")
        v.destroy()
    }

    // The copy button puts the report on the clipboard through SystemActions
    // (review 2026-12-14 second round, Z4-GLM: a hidden text field did).
    QtObject {
        id: clipboardStub
        property string copied: ""
        function copyText(text) { copied = text }
    }
    function test_copyGoesToTheClipboard() {
        const v = make()
        v.clipboard = clipboardStub
        clipboardStub.copied = ""
        const button = findChild(v, "copyButton")
        verify(button)
        button.clicked()
        verify(clipboardStub.copied.indexOf("2.0.0") >= 0, clipboardStub.copied)
        v.destroy()
    }
}
