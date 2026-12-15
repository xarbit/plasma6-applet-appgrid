/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The "42" row says to a screen reader what it shows - the quote is
    English on screen by design, and its accessible name was a translation
    (review 2026-12-14 second round, F25-DS).
*/

import QtQuick
import QtTest

TestCase {
    id: testCase
    name: "AnswerToEverything"

    function test_theNameIsWhatIsShown() {
        const c = Qt.createComponent("../../package/contents/ui/widgets/AnswerToEverything.qml")
        verify(c.status === Component.Ready, c.errorString())
        const row = createTemporaryObject(c, testCase, { queryText: "42", resultsActive: true })
        compare(row.Accessible.name, "42, The Answer to the Ultimate Question of Life, the Universe, and Everything")
    }
}
