/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The one rule for "is this text a search": blank is none, and what counts
    is the text without its outer whitespace. ViewState, the panel and the
    app grid each spelled it; one copy that did not trim hid the recents on
    a lone space (review 2026-12-14, B2-DS; second round Z1-DS, R1-DS (Z)).
    Pure, so it is tested on its own (tst_SearchText).
*/

.pragma library

// @p text without its outer whitespace; "" for none.
function normalized(text) {
    return text === undefined || text === null ? "" : String(text).trim()
}

// Whether @p text is a search: anything but blank.
function isSearch(text) {
    return normalized(text).length > 0
}
