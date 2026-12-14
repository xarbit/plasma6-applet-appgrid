/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Where an app came from, as QML shows it. The keys are C++
    InstallSource's (its detect() gives them); this is the one place that
    turns one into a label, for the app tile's tooltip and the search
    result's chip (review 2026-12-14, A5-DS: each translated its own copy).
    tests/qml/installsource_keys.js holds the two sides to one list.

    The translation functions come in as `t` ({ i18ndc }): a .pragma
    library has no i18n of its own.
*/

.pragma library

var SYSTEM = "System"
var WEB_APP = "Web App"
var FLATPAK = "Flatpak"
var SNAP = "Snap"
var APPIMAGE = "AppImage"

var KEYS = [SYSTEM, WEB_APP, FLATPAK, SNAP, APPIMAGE]

// @p key shown: "System" and "Web App" translated; Flatpak, Snap and
// AppImage are names. An unknown key is shown as it is.
function label(key, t) {
    if (key === SYSTEM)
        return t.i18ndc("dev.xarbit.appgrid", "@info where an app was installed from", "System")
    if (key === WEB_APP)
        return t.i18ndc("dev.xarbit.appgrid", "@info where an app was installed from", "Web App")
    return key || ""
}

// A search result names its source unless it is the system's own package
// manager (the common case, not worth a chip).
function shownOnResult(key) {
    return !!key && key !== SYSTEM
}
