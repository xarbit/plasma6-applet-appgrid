// SPDX-FileCopyrightText: 2026 AppGrid Contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// A dropped file:// URL as a local path. The URL is percent-encoded ("My
// Icons/a b.png" arrives as "My%20Icons/a%20b.png"); a path kept encoded names
// a file that does not exist.
//
// Import as:
//     import "fileurl.js" as FileUrl

.pragma library

// The local path of @p url, or "" when it is not a file:// URL or does not
// decode (a malformed escape from another program's drag).
function localPath(url) {
    const s = String(url === undefined || url === null ? "" : url)
    if (!s.startsWith("file://"))
        return ""
    try {
        return decodeURIComponent(s.substring("file://".length))
    } catch (e) {
        return ""
    }
}

// Whether a dropped @p url is an image the launcher icon takes: a local .png,
// .xpm, .svg or .svgz, the extension in any case - ".PNG" was refused (port
// of main c78f4c0).
function isIconImage(url) {
    const s = String(url === undefined || url === null ? "" : url).toLowerCase()
    return s.startsWith("file:///") && [".png", ".xpm", ".svg", ".svgz"].some(ext => s.endsWith(ext))
}
