/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Flatten grouped-by-category apps into one navigation list plus per-section
    start offsets (prefix sums), so section<->flat-index lookups are O(1) rather
    than re-summed on every read. Pure; CategoryGridView owns the live geometry.
*/

.pragma library

// Flatten groupedApps ([{ category, apps:[...] }]) into a single nav list with
// a parallel prefix-sum array of each section's start offset. Recompute once
// per groupedApps change, not per read.
function flatten(groupedApps) {
    var flat = [];
    var starts = [];
    var groups = groupedApps || [];
    for (var i = 0; i < groups.length; ++i) {
        starts.push(flat.length);
        var apps = groups[i].apps || [];
        for (var j = 0; j < apps.length; ++j)
            flat.push(apps[j]);
    }
    return { flatApps: flat, sectionStartIndices: starts };
}

// Section index owning a given flat index, via the prefix-sum starts. Returns
// the last section whose start is <= flatIndex (so a flat index landing in an
// empty section resolves to the following non-empty one), or -1 for a negative
// index. starts is ascending with starts[0] === 0.
function sectionForFlatIndex(flatIndex, starts) {
    if (flatIndex < 0)
        return -1;
    var result = -1;
    var list = starts || [];
    for (var i = 0; i < list.length; ++i) {
        if (list[i] <= flatIndex)
            result = i;
        else
            break;
    }
    return result;
}

// Up/Down target in the By Category grid, where each section starts a new
// row of `columns` cells. Moves to the same column one row down/up in the
// section; past its edge, into the next/previous non-empty section's
// first/last row, clamped to that row's length. Down at the very end returns
// flatIndex (no move); Up from the first row of the first section returns -1
// (the move leaves the grid). starts: sectionStartIndices; flatLength: the
// number of flat apps.
function verticalTarget(flatIndex, starts, flatLength, columns, down) {
    var list = starts || [];
    var s = sectionForFlatIndex(flatIndex, list);
    if (s < 0 || columns < 1 || flatIndex >= flatLength)
        return down ? flatIndex : -1;
    function len(i) {
        return (i + 1 < list.length ? list[i + 1] : flatLength) - list[i];
    }
    var local = flatIndex - list[s];
    var row = Math.floor(local / columns);
    var col = local % columns;
    if (down) {
        if (local + columns < len(s))
            return flatIndex + columns;
        if ((row + 1) * columns < len(s))
            return list[s] + len(s) - 1; // a shorter last row: its last cell
        for (var n = s + 1; n < list.length; ++n) {
            if (len(n) > 0)
                return list[n] + Math.min(col, len(n) - 1);
        }
        return flatIndex;
    }
    if (row > 0)
        return flatIndex - columns;
    for (var p = s - 1; p >= 0; --p) {
        if (len(p) > 0) {
            var lastRow = Math.floor((len(p) - 1) / columns);
            return list[p] + Math.min(lastRow * columns + col, len(p) - 1);
        }
    }
    return -1;
}
