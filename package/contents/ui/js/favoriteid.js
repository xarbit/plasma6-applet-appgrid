// SPDX-FileCopyrightText: 2026 AppGrid Contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Helpers for KAStats favorite ids. Favorites are stored prefixed with the
// "applications:" scheme; the rest of AppGrid works with bare storage ids
// (basename of the .desktop file). Centralising the conversion here avoids
// scattering the prefix string and its magic length around the codebase.
//
// Import as:
//     import "favoriteid.js" as FavoriteId

.pragma library

const SCHEME = "applications:"
// Kickoff's preferred://<role> (AppUrl::PreferredScheme).
const PREFERRED = "preferred://"

// Returns `id` with the scheme prepended if it isn't already a complete id.
// An id that carries a scheme (preferred://) or is a local path (a file
// favourite, stored bare) is returned unchanged. `null` / `undefined` / empty
// become the bare scheme. The same rule as C++ AppUrl::toFavoriteId
// (src/appurl.h): tests/qml/favoriteid_cases.js holds both to one table.
function toPrefixed(id) {
    if (!id) return SCHEME
    const complete = id.startsWith(SCHEME) || id.startsWith(PREFERRED) || isDocument(id)
    return complete ? id : SCHEME + id
}

// Returns `id` with the scheme stripped if present, otherwise unchanged.
function stripPrefix(id) {
    if (typeof id !== "string") return ""
    return id.startsWith(SCHEME) ? id.substring(SCHEME.length) : id
}

// The storage id of a dropped .desktop file (a file:// URL or a path), the
// way KService names it: the path below an applications directory with "/"
// turned into "-" (applications/kde/foo.desktop -> kde-foo.desktop). Empty
// for a file outside every applications directory: no installed app has
// that id, so a favourite made from its base name would be a ghost, or
// another app with the same file name.
function storageIdFromDesktopUrl(url) {
    let path = String(url === undefined || url === null ? "" : url)
    if (path.startsWith("file://")) {
        try {
            path = decodeURIComponent(path.substring(7))
        } catch (e) {
            return "" // a malformed escape: no installed app's path
        }
    }
    if (!path.endsWith(".desktop"))
        return ""
    const marker = "/applications/"
    const at = path.lastIndexOf(marker)
    if (at < 0)
        return ""
    return path.substring(at + marker.length).split("/").join("-")
}

// Whether @p id is a document favourite - a dropped file: a path or a URL -
// and not an app. The same rule as C++ FavoriteId::isDocument, held to one
// table (favoriteid_cases.js): a path; a URL of any scheme but
// "applications" and "preferred" - unless, without "//", it is a storage id
// with a colon in it ("My:App.desktop"). "mailto:" was an app here and a
// document there (review 2026-12-15, C4-SO).
function isDocument(id) {
    if (!id)
        return false
    if (id.startsWith("/"))
        return true
    const scheme = /^([A-Za-z][A-Za-z0-9+.-]*):/.exec(id)
    if (!scheme)
        return false
    const name = scheme[1].toLowerCase()
    if (name === "applications" || name === "preferred")
        return false
    return id.indexOf("//") >= 0 || !id.split("?action=")[0].endsWith(".desktop")
}
