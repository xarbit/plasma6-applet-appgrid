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
// (src/apps/appurl.h): tests/qml/favoriteid_cases.js holds both to one table.
function toPrefixed(id) {
    if (!id) return SCHEME
    const complete = id.startsWith(SCHEME) || id.startsWith(PREFERRED) || isDocument(id)
    return complete ? id : SCHEME + id
}

// Returns `id` with the scheme stripped if present, otherwise unchanged -
// but an app by the path of its .desktop file (Kickoff's
// "applications:/…/x.desktop") keeps it: bare, it would be the document at
// that path (#243). The same rule as C++ AppUrl::stripScheme.
function stripPrefix(id) {
    if (typeof id !== "string") return ""
    if (!id.startsWith(SCHEME)) return id
    const bare = id.substring(SCHEME.length)
    return isDocument(bare) ? id : bare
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
