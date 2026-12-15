/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The prefix views' titles are headings, said as such to a screen reader -
    they were bold, enlarged labels (review 2026-12-14 second round, F18-DS).
*/

import QtQuick
import QtTest

TestCase {
    id: testCase
    name: "PrefixTitles"

    QtObject {
        id: checker
        property bool hasUpdate: false
        property string latestVersion: ""
        property bool checking: false
        signal checkFinished(bool ok)
        function checkNow() {}
        function openReleasePage() {}
    }

    function test_theTitleIsAHeading_data() {
        return [
            { tag: "hidden", file: "PrefixHiddenView.qml", props: { launchState: null } },
            { tag: "help", file: "PrefixHelpView.qml", props: { showScrollbars: false } },
            { tag: "info", file: "PrefixInfoView.qml", props: { showScrollbars: false, sysInfoProvider: () => ({}), updateChecker: checker } },
        ]
    }
    function test_theTitleIsAHeading(data) {
        const c = Qt.createComponent("../../package/contents/ui/prefix/" + data.file)
        verify(c.status === Component.Ready, c.errorString())
        const view = createTemporaryObject(c, testCase, data.props)
        verify(view)
        const title = findChild(view, "viewTitle")
        verify(title, "a title")
        compare(title.Accessible.role, Accessible.Heading)
    }
}
