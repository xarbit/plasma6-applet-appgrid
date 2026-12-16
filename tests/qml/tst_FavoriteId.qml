/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Coverage for favoriteid.js — the "applications:" prefix helpers used
    to bridge bare AppGrid storage ids and KAStats' scheme-prefixed
    favorite ids. Drag-reorder depends on stable round-tripping, so we
    pin the current contract for every shape we hand to either side.
*/

import QtQuick
import QtTest
import "../../package/contents/ui/js/favoriteid.js" as FavoriteId
import "favoriteid_cases.js" as Cases

TestCase {
    name: "FavoriteId"

    // --- toPrefixed: adds scheme only when no colon is present ---

    // The table AppUrl (C++) is tested against too (test_appurl): the two
    // spellings of the rule agree on every case (review 2026-12-14, E10-DS).
    function test_theSharedTableHoldsHere() {
        verify(Cases.cases.length > 5)
        for (const c of Cases.cases) {
            compare(FavoriteId.toPrefixed(c["in"]), c.prefixed, "toPrefixed " + c["in"])
            compare(FavoriteId.stripPrefix(c["in"]), c.stripped, "stripPrefix " + c["in"])
            compare(FavoriteId.isDocument(c["in"]), c.isDocument, "isDocument " + c["in"])
        }
    }

    function test_toPrefixedAddsSchemeToBareId() {
        compare(FavoriteId.toPrefixed("kate.desktop"),
                "applications:kate.desktop")
    }

    function test_toPrefixedLeavesAlreadyPrefixedAlone() {
        compare(FavoriteId.toPrefixed("applications:kate.desktop"),
                "applications:kate.desktop")
    }

    function test_toPrefixedLeavesForeignSchemeAlone() {
        // A document's URL is complete as it is; a storage id with a colon
        // is not (the shared table has both).
        compare(FavoriteId.toPrefixed("file:///tmp"), "file:///tmp")
    }

    function test_toPrefixedReturnsBareSchemeForFalsy() {
        compare(FavoriteId.toPrefixed(""), "applications:")
        compare(FavoriteId.toPrefixed(null), "applications:")
        compare(FavoriteId.toPrefixed(undefined), "applications:")
    }

    // --- stripPrefix: removes scheme when present, no-op otherwise ---

    function test_stripPrefixRemovesScheme() {
        compare(FavoriteId.stripPrefix("applications:kate.desktop"),
                "kate.desktop")
    }

    function test_stripPrefixLeavesBareIdAlone() {
        compare(FavoriteId.stripPrefix("kate.desktop"), "kate.desktop")
    }

    function test_stripPrefixLeavesForeignSchemeAlone() {
        compare(FavoriteId.stripPrefix("file:///tmp"), "file:///tmp")
    }

    function test_stripPrefixReturnsEmptyForNonString() {
        compare(FavoriteId.stripPrefix(null), "")
        compare(FavoriteId.stripPrefix(undefined), "")
        compare(FavoriteId.stripPrefix(123), "")
        compare(FavoriteId.stripPrefix({}), "")
    }

    // --- round-trip: drag-reorder relies on this being stable ---

    function test_roundTripBareId() {
        const id = "kate.desktop"
        compare(FavoriteId.stripPrefix(FavoriteId.toPrefixed(id)), id)
    }

    function test_roundTripAlreadyPrefixed() {
        const id = "applications:kate.desktop"
        compare(FavoriteId.toPrefixed(FavoriteId.stripPrefix(id)), id)
    }

    function test_storageIdFromDesktopUrl_data() {
        return [
            { tag: "menu app", url: "file:///usr/share/applications/org.kde.kate.desktop", id: "org.kde.kate.desktop" },
            { tag: "subdirectory", url: "file:///usr/share/applications/kde/foo.desktop", id: "kde-foo.desktop" },
            { tag: "user dir", url: "file:///home/u/.local/share/applications/my%20app.desktop", id: "my app.desktop" },
            { tag: "plain path", url: "/var/lib/flatpak/exports/share/applications/org.x.App.desktop", id: "org.x.App.desktop" },
            { tag: "outside", url: "file:///home/u/Desktop/foo.desktop", id: "" },
            { tag: "not desktop", url: "file:///usr/share/applications/readme.txt", id: "" },
            // A malformed escape from another program's drag must not throw
            // and abort the whole drop; it is no installed app.
            { tag: "bad escape", url: "file:///usr/share/applications/bad%zz.desktop", id: "" },
            { tag: "trailing percent", url: "file:///usr/share/applications/tail%.desktop", id: "" },
        ]
    }

    function test_storageIdFromDesktopUrl(data) {
        compare(FavoriteId.storageIdFromDesktopUrl(data.url), data.id)
    }

    // A dropped file is a document favourite; an app id is not, its jump
    // actions neither (review 2026-12-14 second round, F26-GLM).
    function test_isDocument() {
        verify(FavoriteId.isDocument("/home/u/notes.pdf"))
        verify(FavoriteId.isDocument("file:///home/u/notes.pdf"))
        verify(!FavoriteId.isDocument("kate.desktop"))
        verify(!FavoriteId.isDocument("applications:kate.desktop"))
        verify(!FavoriteId.isDocument("kate.desktop?action=new"))
        verify(!FavoriteId.isDocument(""))
    }
}
