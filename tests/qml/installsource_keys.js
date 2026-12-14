// SPDX-FileCopyrightText: 2026 AppGrid Contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The install-source keys, one list for both sides: C++ InstallSource::keys()
// (test_installsource reads the JSON array below) and js/installsource.js
// (tst_InstallSource). A key added on one side fails the other's test
// (review 2026-12-14, A5-DS). Keep it valid JSON from the "[" on.
.pragma library
var keys = ["System", "Web App", "Flatpak", "Snap", "AppImage"]
