// SPDX-FileCopyrightText: 2026 AppGrid Contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// One table for the favourite-id rules, read by both sides that spell them:
// favoriteid.js (tst_FavoriteId) and AppUrl / FavoriteId (test_appurl, which
// reads the JSON array below). A case added here checks both (review
// 2026-12-14, E10-DS; "isDocument" and the colon cases: 2026-12-15, C4-SO,
// C3-SO). Keep it valid JSON from the "[" on.
.pragma library
var cases = [
    {"in": "kate.desktop", "prefixed": "applications:kate.desktop", "stripped": "kate.desktop", "isDocument": false},
    {"in": "applications:kate.desktop", "prefixed": "applications:kate.desktop", "stripped": "kate.desktop", "isDocument": false},
    {"in": "applications:kate.desktop?action=new", "prefixed": "applications:kate.desktop?action=new", "stripped": "kate.desktop?action=new", "isDocument": false},
    {"in": "preferred://browser", "prefixed": "preferred://browser", "stripped": "preferred://browser", "isDocument": false},
    {"in": "/home/u/notes.txt", "prefixed": "/home/u/notes.txt", "stripped": "/home/u/notes.txt", "isDocument": true},
    {"in": "file:///home/u/notes.txt", "prefixed": "file:///home/u/notes.txt", "stripped": "file:///home/u/notes.txt", "isDocument": true},
    {"in": "org.kde.dolphin.desktop", "prefixed": "applications:org.kde.dolphin.desktop", "stripped": "org.kde.dolphin.desktop", "isDocument": false},
    {"in": "", "prefixed": "applications:", "stripped": "", "isDocument": false},
    {"in": "My:App.desktop", "prefixed": "applications:My:App.desktop", "stripped": "My:App.desktop", "isDocument": false},
    {"in": "mailto:someone@example.org", "prefixed": "mailto:someone@example.org", "stripped": "mailto:someone@example.org", "isDocument": true},
    {"in": "applications:/home/u/Desktop/x.desktop", "prefixed": "applications:/home/u/Desktop/x.desktop", "stripped": "applications:/home/u/Desktop/x.desktop", "isDocument": false}
]
