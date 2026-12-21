/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Where the launcher's bars stand (#221), as pure functions: the search
    field, the category bar and the header's actions, each above the apps or
    below them, in the user's order. The panel and the settings read it here.

    On disk (barPlacement) one list from top to bottom, "apps" the line
    between what is above and what is below. The actions stand beside the
    search field (actionsBesideSearch) or in a bar of their own, at their
    place in the list.
*/
.pragma library

// From top to bottom. The actions' place counts once they have their own bar.
var DEFAULT_ORDER = ["search", "categories", "apps", "actions"];

// The stored list, each part once: what nobody knows is dropped, and what is
// missing stands where the default has it - after the part before it there.
function order(stored) {
    var out = [];
    (stored || []).forEach(function (part) {
        if (DEFAULT_ORDER.indexOf(part) >= 0 && out.indexOf(part) < 0)
            out.push(part);
    });
    DEFAULT_ORDER.forEach(function (part, i) {
        if (out.indexOf(part) < 0)
            out.splice(i === 0 ? 0 : out.indexOf(DEFAULT_ORDER[i - 1]) + 1, 0, part);
    });
    return out;
}

// What stands where, from top to bottom, "apps" among it. @p s: { stored,
// actionsBeside, searchFirst } - searchFirst for compact mode, which is the
// search field alone until the apps show below it.
function parts(s) {
    var list = order(s.stored);
    if (s.actionsBeside)
        list = list.filter(function (part) { return part !== "actions"; });
    if (s.searchFirst)
        list = ["search"].concat(list.filter(function (part) { return part !== "search"; }));
    return list;
}

// The stored order once the bars were moved while the actions stood beside
// the search field, and so in no place of their own: they keep the one they
// had, for when they leave it.
function moved(before, now) {
    var out = now.slice();
    if (out.indexOf("actions") < 0)
        out.splice(order(before).indexOf("actions"), 0, "actions");
    return order(out);
}

// The search field stands below the apps.
function searchBelow(list) {
    return list.indexOf("search") > list.indexOf("apps");
}

// @p part stands on the search field's far side from the apps: going away,
// it would move the field while the user types.
function beyondSearch(list, part) {
    var search = list.indexOf("search");
    var at = list.indexOf(part);
    if (at < 0)
        return false;
    return searchBelow(list) ? at > search : at < search;
}

// Which of @p shown (parts from top to bottom) have a divider after them:
// each but the last. None between the search field and the apps.
function dividers(shown) {
    return shown.filter(function (part, i) {
        if (i === shown.length - 1)
            return false;
        var next = shown[i + 1];
        return !((part === "search" && next === "apps") || (part === "apps" && next === "search"));
    });
}

// How much @p shown takes beside the apps: the bars (@p heights by part),
// the dividers and the spacing between all of it.
function chromeHeight(shown, heights, dividerHeight, spacing) {
    var lines = dividers(shown).length;
    var bars = shown.filter(function (part) { return part !== "apps"; });
    return bars.reduce(function (sum, part) { return sum + heights[part]; }, 0)
        + lines * dividerHeight + Math.max(0, shown.length + lines - 1) * spacing;
}
