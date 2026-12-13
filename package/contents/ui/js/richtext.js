/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Text from outside - a desktop entry's Name or Comment, a runner result, a
    menu caption - shown where Qt may read it as markup. Labels use
    textFormat: Text.PlainText; these helpers are for the places that cannot:
    the attached tooltips (one shared instance, AutoText) and rich text that
    AppGrid builds itself (the mnemonic underline).
*/

.pragma library

// Escape &, < and > so the text cannot open a tag or an entity.
function escape(text) {
    return String(text === undefined || text === null ? "" : text)
        .replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;")
}

// Show plain text through a label that sniffs for markup (AutoText): escape
// it and make it unambiguously rich, so it renders literally - no tags, no
// <img> fetched - with its line breaks kept.
function plainAsRich(text) {
    const escaped = escape(text)
    return escaped.length > 0 ? "<span>" + escaped.replace(/\n/g, "<br>") + "</span>" : ""
}

// For a label whose text format cannot be set to plain text (a button's
// text is AutoText): "&" would read as a mnemonic marker there, which breaks
// escape(). A word joiner (U+2060, zero width) after every "<" keeps Qt from
// seeing a tag, so the text shows as typed - "<b>" stays "<b>", an <img> is
// never fetched. Not for native menus: menuentries.js plain() is theirs.
function neutralize(text) {
    return String(text === undefined || text === null ? "" : text).replace(/</g, "<\u2060")
}

// Whether typed text runs right to left: its first strong character is
// Hebrew, Arabic, Syriac, Thaana, N'Ko or another RTL script - also one past
// U+FFFF (Adlam, Hanifi Rohingya, ...), read by code point, not UTF-16 unit.
function isRightToLeft(text) {
    const s = String(text === undefined || text === null ? "" : text)
    for (const ch of s) {
        const c = ch.codePointAt(0)
        if ((c >= 0x0590 && c <= 0x08FF) || (c >= 0xFB1D && c <= 0xFDFF) || (c >= 0xFE70 && c <= 0xFEFF)
                || (c >= 0x10800 && c <= 0x10FFF) || (c >= 0x1E800 && c <= 0x1EFFF))
            return true
        if ((c >= 0x41 && c <= 0x5A) || (c >= 0x61 && c <= 0x7A) || c >= 0xC0)
            return false // a strong left-to-right letter came first
    }
    return false
}

