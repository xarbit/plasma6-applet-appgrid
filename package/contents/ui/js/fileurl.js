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

// A file:// URL for a local @p path, each segment percent-encoded: a "#", "?"
// or "%" in a name (Wine, Steam entries) would otherwise start a fragment or
// a query. The inverse of localPath() (review 2026-12-13, F27-GLM).
function toFileUrl(path) {
    return path ? "file://" + String(path).split("/").map(encodeURIComponent).join("/") : ""
}
