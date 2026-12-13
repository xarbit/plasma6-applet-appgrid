/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Where a dragged favourite is over a target cell: on its icon (fold into
    a folder), past its centre in the direction of travel (reorder), or
    before it (neutral). Pure geometry, out of FavoritesReorderArea so it
    tests on its own (review 2026-12-13, F26-GLM).
*/

.pragma library

var NEUTRAL = 0;
var FOLD = 1;
var REORDER = 2;

// @p pos the pointer, @p rect the target's icon in the same coordinates,
// @p sourceIdx / @p targetIdx grid indices, @p cols the grid's columns.
function zone(pos, rect, sourceIdx, targetIdx, cols) {
    if (pos.x >= rect.x && pos.x <= rect.x + rect.width && pos.y >= rect.y && pos.y <= rect.y + rect.height)
        return FOLD;
    if (sourceIdx < 0)
        return NEUTRAL;
    // Direction of travel, source -> target, from the grid indices, not the
    // source delegate's pixel centre: itemAtIndex(sourceIdx) can be null right
    // after open (or once the source recycles mid-drag), and the old
    // horizontal fallback then misread a vertical approach as a reorder -
    // swapping instead of folding on the first drag (#200).
    var c = cols || 1;
    var dx = (targetIdx % c) - (sourceIdx % c);
    var dy = Math.floor(targetIdx / c) - Math.floor(sourceIdx / c);
    var len = Math.hypot(dx, dy) || 1;
    dx /= len;
    dy /= len;
    // The pointer's offset from the icon centre, projected onto the travel
    // direction: past it (the far side) reorders, before it stays neutral.
    var proj = (pos.x - (rect.x + rect.width / 2)) * dx + (pos.y - (rect.y + rect.height / 2)) * dy;
    return proj > 0 ? REORDER : NEUTRAL;
}
