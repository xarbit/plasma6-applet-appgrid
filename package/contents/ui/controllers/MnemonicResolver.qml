/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Pure-logic component that assigns Alt+letter mnemonics to a list of
    labels (first unused uppercase letter wins). Used by CategoryBar;
    covered by tst_MnemonicResolver.qml.
*/

import QtQuick

QtObject {
    id: resolver

    // Ordered list of labels. Index in map indicates assignment.
    property var names: []

    readonly property var map: {
        var used = {}
        var m = {}
        for (var i = 0; i < names.length; i++) {
            var name = names[i]
            for (var j = 0; j < name.length; j++) {
                var ch = name.charAt(j).toUpperCase()
                // One character only: "ß" upper-cases to "SS", which compares
                // between "A" and "Z" as a string but is no key's letter.
                if (ch.length === 1 && ch >= 'A' && ch <= 'Z' && !used[ch]) {
                    used[ch] = true
                    m[ch] = name
                    break
                }
            }
        }
        return m
    }

    // Returns the index of the assigned mnemonic letter in `name`, or -1.
    // Compares character by character, as the assignment does: upper-casing
    // the whole name can change its length ("ß" -> "SS") and shift the index.
    function indexFor(name) {
        for (var letter in map) {
            if (map[letter] !== name)
                continue
            for (var j = 0; j < name.length; j++) {
                if (name.charAt(j).toUpperCase() === letter)
                    return j
            }
        }
        return -1
    }

    // The name is outside text (a menu caption, a .directory Name): escape
    // it before it goes into rich text, or a "<" swallows the rest.
    function _escape(text) {
        return text.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;")
    }

    // Returns the name with the mnemonic letter wrapped in <u>...</u>,
    // or the plain name when no mnemonic was assigned; escaped either way.
    function richTextFor(name) {
        var idx = indexFor(name)
        if (idx < 0) return _escape(name)
        return _escape(name.substring(0, idx))
            + "<u>" + _escape(name.charAt(idx)) + "</u>"
            + _escape(name.substring(idx + 1))
    }

    // Resolves a key code (Qt.Key_A..Qt.Key_Z) to the assigned name, or "".
    function nameForKey(key) {
        var letter = String.fromCharCode(key).toUpperCase()
        return map[letter] || ""
    }
}
