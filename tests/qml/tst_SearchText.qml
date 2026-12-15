/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The one rule for "is this text a search" (searchtext.js): blank is none.
    ViewState, the panel and the app grid each spelled it, and one copy that
    did not trim hid the recents on a lone space (review 2026-12-14, B2-DS,
    second round Z1-DS and R1-DS (Z)).
*/

import QtQuick
import QtTest

import "../../package/contents/ui/js/searchtext.js" as SearchText

TestCase {
    name: "SearchText"

    function test_blankIsNoSearch_data() {
        return [
            { tag: "empty", text: "", search: false, normalized: "" },
            { tag: "space", text: " ", search: false, normalized: "" },
            { tag: "tab and newline", text: "\t\n", search: false, normalized: "" },
            { tag: "undefined", text: undefined, search: false, normalized: "" },
            { tag: "null", text: null, search: false, normalized: "" },
            { tag: "word", text: "kate", search: true, normalized: "kate" },
            { tag: "padded", text: "  kate  ", search: true, normalized: "kate" },
            { tag: "inner space", text: "kate editor", search: true, normalized: "kate editor" },
        ]
    }
    function test_blankIsNoSearch(data) {
        compare(SearchText.isSearch(data.text), data.search)
        compare(SearchText.normalized(data.text), data.normalized)
    }
}
