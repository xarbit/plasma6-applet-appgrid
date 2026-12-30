/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The header's buttons, as pure functions: one ordered list of the built-in
    actions and the user's own, each on or off, and how many stand in the
    header - the rest go into the overflow (⋮) menu. The live strip, the
    settings page and its preview all read them here.

    On disk (headerActions) the list is "id", or "id:off" for one switched
    off; a user's own action is in it by its id (custom-1), its record in
    customHeaderActions. One that stands apart from the others in a bar of
    their own is in headerActionPositions as "id:left", "id:center" or
    "id:right" (left and right as on the screen); the rest stand together,
    where the bar's alignment puts them.
    How many: headerButtonsAuto, or headerButtonsMax.
    1.9 wrote a place for each ("id:bar", "id:menu") instead: read in the
    order it showed - the bar's first, then the menu's - until the page saves
    it anew. As many as fit there too, the default for all (owner,
    2026-12-21); by hand, as many as the bar had.

    No QML/Plasma deps so the logic is unit-testable in isolation.
*/
.pragma library

// Default freedesktop icon for the overflow (⋮) menu button when the user has
// not picked a custom one (#190). Shared by the live strip and the settings
// preview so the two never drift.
var MENU_BUTTON_DEFAULT_ICON = "overflow-menu";

// The search field's share of the header, at least: the buttons get the rest,
// and what does not fit goes into the menu. By share, not by the
// placeholder's length, which differs with the language. By eye (owner,
// 2026-12-21): from 62 % down until three short labels stand beside it at
// five icons per row.
var SEARCH_SHARE = 0.58;
// And never less than this many grid units.
var SEARCH_LEAST = 10;

// The built-in actions in their default order. `place` is where 1.9 put one
// its list did not name ("bar" or "menu").
var CATALOGUE = [
    { id: "updateCheck", place: "bar", icon: "system-software-update" },
    { id: "sleep", place: "bar", icon: "system-suspend" },
    { id: "restart", place: "bar", icon: "system-reboot" },
    { id: "shutdown", place: "bar", icon: "system-shutdown" },
    { id: "lock", place: "menu", icon: "system-lock-screen" },
    { id: "logout", place: "menu", icon: "system-log-out" },
    { id: "switchuser", place: "menu", icon: "system-switch-user" },
    { id: "hibernate", place: "menu", icon: "system-suspend-hibernate" },
    // Opens the launcher's settings (the daemon's window, or the applet config
    // for the panel variant) — KRunner-style in-launcher access (#191).
    { id: "settings", place: "menu", icon: "configure" },
    // Keeps the launcher open, as KRunner's and Kickoff's pin: an app
    // dragged to or from another window, or one launched, leaves it up
    // (#11).
    { id: "pin", place: "bar", icon: "window-pin" },
];

// Where a row stands apart from the others in a bar of their own: at the
// screen's left edge, in the middle of the bar, at its right edge. "" is
// with the others.
var POSITION_LEFT = "left";
var POSITION_CENTER = "center";
var POSITION_RIGHT = "right";
var POSITIONS = [POSITION_LEFT, POSITION_CENTER, POSITION_RIGHT];

function _known(id) {
    for (var i = 0; i < CATALOGUE.length; ++i) {
        if (CATALOGUE[i].id === id)
            return CATALOGUE[i];
    }
    return null;
}

// Freedesktop icon name for an action id, or empty for an unknown id. Single
// source for both the live header strip and the config editor.
function iconFor(id) {
    var known = _known(id);
    return known ? known.icon : "";
}

// The stored list as { rows, auto, max }: rows is [{ id, on, custom }] in
// order, custom the user's record or null; auto and max say how many stand
// in the header. An unknown id is dropped; what the list does not name - an
// action of a later release, one just added - follows at the end, on.
// @p s: { headerActions, positions (headerActionPositions), customs
// (customheaderactions.js parse()), auto, max, universalBuild, available };
// updateCheck is there in universal builds only. Each row has its position
// ("" with the others, or one of POSITIONS).
// What the list names and this build does not have is kept apart, as `absent`
// ([{ token, after }], after the row it follows): saved, it is still there for
// the build that has it.
// 1.9's bar counts what of it can run (@p available, as for shown()): one
// that cannot left no gap for the menu's first to fill.
function state(s) {
    var customs = s.customs || [];
    var positions = {};
    (s.positions || []).forEach(function (t) {
        var parts = String(t).split(":");
        if (parts.length === 2 && POSITIONS.indexOf(parts[1]) >= 0)
            positions[parts[0]] = parts[1];
    });
    var records = {};
    for (var i = 0; i < customs.length; ++i)
        records[customs[i].id] = customs[i];
    var tokens = s.headerActions || [];
    var legacy = tokens.some(function (t) { return /:(bar|menu)$/.test(String(t)); });
    var found = [];
    var seen = {};
    function add(id, place) {
        var custom = _known(id) ? null : (records[id] || null);
        if (seen[id] || (!_known(id) && !custom))
            return;
        seen[id] = true;
        found.push({ id: id, place: place, custom: custom, absent: id === "updateCheck" && s.universalBuild === false });
    }
    for (var j = 0; j < tokens.length; ++j) {
        var token = String(tokens[j]);
        var sep = token.indexOf(":");
        // A place nobody knows is off, as 1.9 has it.
        add(sep < 0 ? token : token.substring(0, sep), sep < 0 ? "bar" : token.substring(sep + 1));
    }
    CATALOGUE.forEach(function (c) { add(c.id, c.place); });
    customs.forEach(function (c) { add(c.id, c.placement); });
    var inBar = found.filter(function (f) { return f.place === "bar"; });
    if (legacy) {
        found = inBar.concat(found.filter(function (f) { return f.place === "menu"; }),
                             found.filter(function (f) { return f.place !== "bar" && f.place !== "menu"; }));
    }
    function row(f) { return { id: f.id, on: f.place === "bar" || f.place === "menu", custom: f.custom, position: positions[f.id] || "" }; }
    var absent = [];
    found.forEach(function (f, i) {
        if (f.absent)
            absent.push({ token: _token(row(f)), after: i > 0 ? found[i - 1].id : "", position: row(f).position ? f.id + ":" + row(f).position : "" });
    });
    found = found.filter(function (f) { return !f.absent; });
    return {
        rows: found.map(row),
        absent: absent,
        auto: s.auto !== false,
        max: legacy ? shown(inBar.map(row), s.available).filter(counts).length : (s.max === undefined ? 4 : s.max)
    };
}

// One apart from the others in a bar of their own (apart, ActionStrip)
// stands where it was put, never in the menu: the room it takes is the
// bar's. The update button is there only while there is an update: it
// stands in the header beside the others, not in place of one.
function counts(row) { return row.id !== "updateCheck" && !row.apart; }

// The rows that show: on, and possible now - a built-in one by @p available
// ({ id: bool }, one missing is not), the user's own when it has a command.
function shown(rows, available) {
    return rows.filter(function (r) {
        return r.on && (r.custom ? r.custom.command.length > 0 : !!(available && available[r.id]));
    });
}

// What of @p shownRows stands in the header, and what goes into the menu.
function split(shownRows, count) {
    var bar = [];
    var menu = [];
    var used = 0;
    shownRows.forEach(function (r) {
        if (!counts(r))
            bar.push(r);
        else if (used < count) {
            ++used;
            bar.push(r);
        } else
            menu.push(r);
    });
    return { bar: bar, menu: menu };
}

// The room the buttons have in a header @p rowWidth wide: the search field
// keeps its share, and SEARCH_LEAST @p gridUnits where the share is less.
function room(rowWidth, spacing, gridUnit) {
    return Math.max(0, Math.min(rowWidth * (1 - SEARCH_SHARE), rowWidth - SEARCH_LEAST * gridUnit) - spacing);
}

// How many of @p shownRows, each @p widths[i] wide, stand in @p available
// room: all of them, or as many as leave room for the menu button.
function fitting(shownRows, widths, spacing, menuWidth, available) {
    var counted = [];
    shownRows.forEach(function (r, i) {
        if (counts(r))
            counted.push(widths[i]);
        else
            available -= widths[i] + spacing;
    });
    var used = 0;
    var count = 0;
    for (var i = 0; i < counted.length; ++i) {
        used += counted[i] + (i > 0 ? spacing : 0);
        if (used + (i < counted.length - 1 ? spacing + menuWidth : 0) <= available)
            count = i + 1;
    }
    return count;
}

function _token(row) { return row.on ? row.id : row.id + ":off"; }

// The rows as the settings store them: the order with what is off, and the
// user's records in that order. @p absent: state()'s, back after the row it
// followed, or at the end where that is gone.
function serialize(rows, absent) {
    var tokens = rows.map(_token);
    (absent || []).forEach(function (a) {
        var at = a.after === "" ? 0 : rows.findIndex(function (r) { return r.id === a.after; }) + 1;
        tokens.splice(at > 0 || a.after === "" ? at : tokens.length, 0, a.token);
    });
    return {
        headerActions: tokens,
        headerActionPositions: rows.filter(function (r) { return !!r.position; }).map(function (r) { return r.id + ":" + r.position; })
            .concat((absent || []).filter(function (a) { return !!a.position; }).map(function (a) { return a.position; })),
        customHeaderActions: rows.filter(function (r) { return !!r.custom; }).map(function (r) { return r.custom; })
    };
}

// @p rows by where they stand in a bar of their own: { group, left,
// center, right } - those together (where the bar's alignment puts them),
// and those apart at each position. Beside the search field all of them
// are together.
function byPosition(rows, ownBar) {
    function at(position) { return rows.filter(function (r) { return ownBar && r.position === position; }); }
    return {
        group: rows.filter(function (r) { return !ownBar || POSITIONS.indexOf(r.position) < 0; }),
        left: at(POSITION_LEFT),
        center: at(POSITION_CENTER),
        right: at(POSITION_RIGHT)
    };
}

// The rows in the default order, the user's own after the built-in ones as
// they were; what is off stays off.
function defaultOrder(rows) {
    var out = [];
    CATALOGUE.forEach(function (c) {
        rows.forEach(function (r) {
            if (r.id === c.id)
                out.push(r);
        });
    });
    return out.concat(rows.filter(function (r) { return !!r.custom; }));
}
