/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Outside text shown through an AutoText label renders literally.
*/

import QtQuick
import QtTest
import org.kde.plasma.components as PlasmaComponents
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

    function test_isRightToLeft_data() {
        return [
            { tag: "latin", text: "kate", rtl: false },
            { tag: "hebrew", text: "\u05D4\u05D2\u05D3", rtl: true },
            { tag: "arabic", text: "\u0625\u0639\u062F", rtl: true },
            { tag: "digits then hebrew", text: "12 \u05D4", rtl: true },
            { tag: "latin then hebrew", text: "a \u05D4", rtl: false },
            { tag: "empty", text: "", rtl: false },
            { tag: "adlam (past U+FFFF)", text: "\uD83A\uDD00\uD83A\uDD01", rtl: true },
            { tag: "latin past U+FFFF first", text: "\uD835\uDC00 \u05D4", rtl: false },
        ]
    }

    function test_isRightToLeft(data) {
        compare(RichText.isRightToLeft(data.text), data.rtl)
    }

    // Menu items read "&" as a mnemonic, so escaping cannot be used there;
    // a word joiner after "<" leaves no tag for Qt to find.
    function test_neutralize() {
        compare(RichText.neutralize("Kate"), "Kate")
        compare(RichText.neutralize("<b>x</b>"), "<\u2060b>x<\u2060/b>")
        compare(RichText.neutralize(undefined), "")
        verify(RichText.neutralize("<img src=\"http://x\">").indexOf("<img") < 0)
    }

    // A menu item given neutralized markup shows it literally: an <img> is
    // never loaded, "<b>" is not bold.
    Component {
        id: menuComponent
        PlasmaComponents.Menu {
            property alias item: entry
            PlasmaComponents.MenuItem { id: entry; text: RichText.neutralize("<b>Bold</b>") }
        }
    }

    function test_menuItemShowsNeutralizedMarkupLiterally() {
        const menu = createTemporaryObject(menuComponent, testCase)
        menu.popup(testCase, 0, 0)
        tryVerify(() => menu.opened)
        const find = o => {
            if (o && o.textFormat !== undefined && o.text !== undefined) return o
            for (let i = 0; o && o.children && i < o.children.length; ++i) {
                const r = find(o.children[i]); if (r) return r
            }
            return null
        }
        const label = find(menu.item.contentItem)
        verify(label, "the item's label")
        const plain = createTemporaryQmlObject("import QtQuick; Text { textFormat: Text.PlainText; text: \"<b>Bold</b>\" }", testCase)
        verify(Math.abs(label.contentWidth - plain.contentWidth) < plain.contentWidth * 0.25,
               "as wide as the literal text: " + label.contentWidth + " vs " + plain.contentWidth)
    }
}
