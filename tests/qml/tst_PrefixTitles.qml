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

    function test_theTitleIsAHeading_data() {
        return [
            { tag: "help", file: "PrefixHelpView.qml", props: { showScrollbars: false } },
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
