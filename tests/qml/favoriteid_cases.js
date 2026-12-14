// SPDX-FileCopyrightText: 2026 AppGrid Contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// One table for the favourite-id rule, read by both sides that spell it:
// favoriteid.js (tst_FavoriteId) and AppUrl (test_appurl, which reads the
// JSON array below). A case added here checks both (review 2026-12-14,
// E10-DS). Keep it valid JSON from the "[" on.
.pragma library
var cases = [
    {"in": "kate.desktop", "prefixed": "applications:kate.desktop", "stripped": "kate.desktop"},
    {"in": "applications:kate.desktop", "prefixed": "applications:kate.desktop", "stripped": "kate.desktop"},
    {"in": "applications:kate.desktop?action=new", "prefixed": "applications:kate.desktop?action=new", "stripped": "kate.desktop?action=new"},
    {"in": "preferred://browser", "prefixed": "preferred://browser", "stripped": "preferred://browser"},
    {"in": "/home/u/notes.txt", "prefixed": "/home/u/notes.txt", "stripped": "/home/u/notes.txt"},
    {"in": "file:///home/u/notes.txt", "prefixed": "file:///home/u/notes.txt", "stripped": "file:///home/u/notes.txt"},
    {"in": "org.kde.dolphin.desktop", "prefixed": "applications:org.kde.dolphin.desktop", "stripped": "org.kde.dolphin.desktop"},
    {"in": "", "prefixed": "applications:", "stripped": ""}
]
