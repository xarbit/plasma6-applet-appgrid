/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Pure helpers for user-defined custom header actions (#196). Each action runs
    a user command — optionally in the configured terminal — and is configurable
    in the Actions settings page (label, icon, command, placement).

    The config's customHeaderActions is a list of objects with the fields
    { id, label, icon, command, runInTerminal, placement } (on disk each is a
    group of its own, see AppGridConfigBase). Their place among the built-in
    ones, and whether they are on, is headerActions' (headeractions.js);
    `placement` is what 1.9 used, read for an action that list does not name.

    No QML/Plasma deps so the logic is unit-testable in isolation.
*/
.pragma library

var DEFAULT_ICON = "utilities-terminal-symbolic";
var PLACEMENTS = ["bar", "menu", "off"];

function _normalizePlacement(p) {
    return PLACEMENTS.indexOf(p) >= 0 ? p : "menu";
}

// Normalize the config list into entry objects. Anything that is not an
// object, or has no usable id, is dropped. Fields are normalized (default icon, valid placement, boolean
// runInTerminal, trimmed strings). One without a command is kept; the header
// does not show it (headeractions.js shown()).
function parse(configList) {
    var out = [];
    var list = configList || [];
    var seen = {};
    for (var i = 0; i < list.length; ++i) {
        var entry = list[i];
        if (!entry || typeof entry !== "object")
            continue;
        var id = entry.id ? String(entry.id) : "";
        if (!id || seen[id])
            continue;
        seen[id] = true;
        out.push({
            id: id,
            label: entry.label ? String(entry.label).trim() : "",
            icon: entry.icon ? String(entry.icon).trim() : DEFAULT_ICON,
            command: entry.command ? String(entry.command).trim() : "",
            runInTerminal: entry.runInTerminal === true,
            placement: _normalizePlacement(entry.placement)
        });
    }
    return out;
}

// The editor's entries as the config list stores them.
// Empty-command rows are dropped so a half-finished entry never persists or
// shows in the header; the icon falls back to the terminal default.
function serialize(entries) {
    var out = [];
    var list = entries || [];
    for (var i = 0; i < list.length; ++i) {
        var e = list[i];
        var command = e.command ? String(e.command).trim() : "";
        if (!command)
            continue;
        out.push({
            // Clear of the ids already out and of every explicit one still to
            // come: "custom-1" minted here and given later would collide, and
            // parse() keeps the first (review 2026-12-13, E11-GLM).
            id: e.id ? String(e.id) : makeId(_idsOf(out).concat(_idsOf(list).filter(Boolean))),
            label: e.label ? String(e.label).trim() : "",
            icon: e.icon ? String(e.icon).trim() : DEFAULT_ICON,
            command: command,
            runInTerminal: e.runInTerminal === true,
            placement: _normalizePlacement(e.placement)
        });
    }
    return out;
}

function _idsOf(entries) {
    var ids = [];
    for (var i = 0; i < entries.length; ++i)
        ids.push(entries[i].id);
    return ids;
}

// Display label for a custom action: the user label, or the command itself as a
// fallback so an icon-only/unlabelled action still reads in tooltips/menus.
function displayLabel(entry) {
    return entry.label && entry.label.length > 0 ? entry.label : entry.command;
}

// Fresh id not colliding with existing ones: "custom-<n>" with the lowest free
// n. Deterministic (no RNG) so the editor and tests are reproducible.
function makeId(existingIds) {
    var used = {};
    var ids = existingIds || [];
    for (var i = 0; i < ids.length; ++i)
        used[String(ids[i])] = true;
    var n = 1;
    while (used["custom-" + n])
        ++n;
    return "custom-" + n;
}

// A blank record for a new action.
function blank(existingIds) {
    return {
        id: makeId(existingIds),
        label: "",
        icon: DEFAULT_ICON,
        command: "",
        runInTerminal: false,
        placement: "bar"
    };
}
