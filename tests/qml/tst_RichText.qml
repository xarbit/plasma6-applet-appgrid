/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Outside text shown through an AutoText label renders literally.
*/

import QtQuick
import QtTest
import "../../package/contents/ui/js/richtext.js" as RichText

TestCase {
    id: testCase
    name: "RichText"
    when: windowShown

    Text { id: autoText }
    Text { id: plainText; textFormat: Text.PlainText }

    function test_escape() {
        compare(RichText.escape("a<b>&c"), "a&lt;b&gt;&amp;c")
        compare(RichText.escape(undefined), "")
    }

    // What the user sees: the same characters as plain text would show.
    function test_plainAsRichRendersLiterally_data() {
        return [
            { tag: "markup", text: "<b>Firefox</b>" },
            { tag: "image", text: "Bank <img src=\"http://127.0.0.1:9/x.png\"> login" },
            { tag: "heart", text: "Games <3 Fun" },
            { tag: "ampersand", text: "Audio & Video" },
        ]
    }

    function test_plainAsRichRendersLiterally(data) {
        autoText.text = RichText.plainAsRich(data.text)
        plainText.text = data.text
        compare(autoText.contentWidth, plainText.contentWidth)
    }

    function test_plainAsRichKeepsLineBreaks() {
        autoText.text = RichText.plainAsRich("Kate\nText editor")
        plainText.text = "Kate\nText editor"
        compare(autoText.lineCount, 2)
        compare(autoText.contentWidth, plainText.contentWidth)
    }
}
