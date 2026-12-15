/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Coverage for fileurl.js: a dropped file:// URL becomes the decoded local
    path (a launcher image under "My Icons/" must be found).
*/

import QtQuick
import QtTest

import "fileurl.js" as FileUrl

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

    // A dropped launcher icon: a local .png, .xpm, .svg or .svgz, the
    // extension in any case - ".PNG" was refused (port of main c78f4c0).
    function test_isIconImage_data() {
        return [
            { tag: "png", url: "file:///home/u/a.png", taken: true },
            { tag: "PNG", url: "file:///home/u/a.PNG", taken: true },
            { tag: "Svgz", url: "file:///home/u/a.Svgz", taken: true },
            { tag: "jpg", url: "file:///home/u/a.jpg", taken: false },
            { tag: "remote", url: "https://example.org/a.png", taken: false },
        ]
    }
    function test_isIconImage(data) {
        compare(FileUrl.isIconImage(data.url), data.taken)
    }
}
