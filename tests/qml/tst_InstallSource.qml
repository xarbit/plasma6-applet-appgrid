/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    js/installsource.js: the same keys as C++ InstallSource (one shared
    list), a label for each, and which a search result names (review
    2026-12-14, A5-DS).
*/

import QtQuick
import QtTest

import "../../package/contents/ui/js/installsource.js" as InstallSource
import "installsource_keys.js" as Shared

TestCase {
    name: "InstallSource"

    readonly property var t: ({ i18ndc: (domain, context, text) => "[" + text + "]" })

    function test_theKeysAreTheSharedList() {
        compare(InstallSource.KEYS, Shared.keys)
    }

    function test_labels() {
        compare(InstallSource.label("System", t), "[System]", "translated")
        compare(InstallSource.label("Web App", t), "[Web App]", "translated")
        compare(InstallSource.label("Flatpak", t), "Flatpak", "a name")
        compare(InstallSource.label("Nix", t), "Nix", "unknown: as it is")
        compare(InstallSource.label(undefined, t), "")
    }

    function test_aResultNamesAllButTheSystem() {
        verify(!InstallSource.shownOnResult("System"))
        verify(!InstallSource.shownOnResult(""))
        verify(InstallSource.shownOnResult("Flatpak"))
        verify(InstallSource.shownOnResult("Web App"))
    }
}
