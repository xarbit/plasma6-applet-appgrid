/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Pure-logic component that assigns Alt+letter mnemonics to a list of
    labels (first unused letter wins, in any script with upper and lower
    case: "С" of "Сеть" as much as "N" of "Network"). Used by CategoryBar;
    covered by tst_MnemonicResolver.qml.
*/

import QtQuick

QtObject {
    id: resolver

    // Ordered list of names. Index in map indicates assignment.
    property var names: []
    // (name) -> the label its letter is picked from; null: the name itself.
    property var labelOf: null

    function _label(name) {
        return labelOf ? labelOf(name) : name
    }

    readonly property var map: {
        var used = {}
        var m = {}
        for (let i = 0; i < names.length; i++) {
            const name = names[i]
            const label = _label(name)
            for (let j = 0; j < label.length; j++) {
                const ch = label.charAt(j).toUpperCase()
                // A letter of a cased script - Latin, Cyrillic, Greek,
                // Armenian... - not only A-Z: in Russian or Greek no tab got
                // one (review 2026-12-13, Z8-GLM). Qt reports such a key by
                // its upper-case code point, which nameForKey() reads. One
                // character only: "ß" upper-cases to "SS", no key's letter.
                if (ch.length === 1 && ch !== ch.toLowerCase() && !used[ch]) {
                    used[ch] = true
                    m[ch] = name
                    break
                }
            }
        }
        return m
    }

    // Returns the index of the assigned mnemonic letter in the label of
    // `name`, or -1.
    // Compares character by character, as the assignment does: upper-casing
    // the whole label can change its length ("ß" -> "SS") and shift the index.
    function indexFor(name) {
        for (let letter in map) {
            if (map[letter] !== name)
                continue
            const label = _label(name)
            for (let j = 0; j < label.length; j++) {
                if (label.charAt(j).toUpperCase() === letter)
                    return j
            }
        }
        return -1
    }

    // The label is outside text (a menu caption, a .directory Name): escape
    // it before it goes into rich text, or a "<" swallows the rest.
    function _escape(text) {
        return text.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;")
    }

    // Returns the label of `name` with the mnemonic letter wrapped in
    // <u>...</u>, or the plain label when no mnemonic was assigned; escaped
    // either way.
    function richTextFor(name) {
        var label = _label(name)
        var idx = indexFor(name)
        if (idx < 0) return _escape(label)
        return _escape(label.substring(0, idx))
            + "<u>" + _escape(label.charAt(idx)) + "</u>"
            + _escape(label.substring(idx + 1))
    }

    // The letter assigned to `name`, or "".
    function letterFor(name) {
        for (let letter in map) {
            if (map[letter] === name)
                return letter
        }
        return ""
    }

    // Resolves a letter key's code (Qt's code is the upper-case letter's
    // code point, Qt.Key_A or U+0421 alike) to the assigned name, or "".
    function nameForKey(key) {
        var letter = String.fromCharCode(key).toUpperCase()
        return map[letter] || ""
    }

    // Whether @p key is a letter key a mnemonic can be (any cased script).
    function isLetterKey(key) {
        const ch = String.fromCharCode(key)
        return key > 0x40 && ch.length === 1 && ch !== ch.toLowerCase()
    }
}
