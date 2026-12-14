/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Coverage for fileurl.js: a dropped file:// URL becomes the decoded local
    path (a launcher image under "My Icons/" must be found).
*/

import QtQuick
import QtTest

import "../../package/contents/ui/js/fileurl.js" as FileUrl

TestCase {
    name: "FileUrl"

    function test_localPath_data() {
        return [
            { tag: "plain", url: "file:///home/u/icon.png", path: "/home/u/icon.png" },
            { tag: "spaces", url: "file:///home/u/My%20Icons/a%20b.png", path: "/home/u/My Icons/a b.png" },
            { tag: "percent", url: "file:///home/u/100%25.svg", path: "/home/u/100%.svg" },
            { tag: "not a file", url: "https://example.org/a.png", path: "" },
            { tag: "bad escape", url: "file:///home/u/bad%zz.png", path: "" },
            { tag: "empty", url: "", path: "" },
        ]
    }

    function test_localPath(data) {
        compare(FileUrl.localPath(data.url), data.path)
    }

    // The way back: each segment encoded, so "#" or "?" in a name stays in
    // the path (review 2026-12-13, F27-GLM).
    function test_toFileUrl() {
        compare(FileUrl.toFileUrl("/apps/a #1?.desktop"), "file:///apps/a%20%231%3F.desktop")
        compare(FileUrl.localPath(FileUrl.toFileUrl("/apps/a #1?.desktop")), "/apps/a #1?.desktop")
        compare(FileUrl.toFileUrl(""), "")
    }
}
