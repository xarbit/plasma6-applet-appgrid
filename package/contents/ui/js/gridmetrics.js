/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Shared grid-cell sizing. The labelled cell height is used by AppGridView,
    the category grid, and GridPanel's pre-layout size estimate; they must
    stay equal or the bottom row clips. Single source of truth here.
*/

.pragma library

// Height of a grid cell showing an icon plus its (up to two-line) label.
// The icon keeps its discrete preset size; only the label/spacing overhead
// scales by textScale so smaller presets get proportionally tighter cells
// instead of a tiny icon floating in a fixed-overhead square. textScale
// follows the size preset (Scale.textScale) and is pinned to 1.0 when the
// user decoupled text size (#167). Kirigami.Units values are passed in so
// this stays a pure, testable function with no QML context dependency.
function labelledCellHeight(iconSize, gridUnit, smallSpacing, textScale) {
    var s = textScale === undefined ? 1 : textScale
    return iconSize + (gridUnit * 3 + smallSpacing * 2) * s
}

// The app icon's size for the iconSize setting (0 small, 1 medium, 2 large).
// @p sizes: Kirigami.Units.iconSizes.
function iconSize(preset, sizes) {
    return preset === 0 ? sizes.medium : preset === 1 ? sizes.large : sizes.huge
}

// Width of a labelled grid cell. By default cells are square — width tracks
// height so the label gets the full cell width (Kickoff: cellWidth ==
// cellHeight == gridCellSize), which keeps long single-word names like
// "KwalletManager" on one line (#177). reduceSpacing trims one gridUnit of the
// width overhead for a tighter horizontal grid (the pre-#177 width); the row
// height is unchanged, so labels still fit but may wrap a touch sooner.
function labelledCellWidth(iconSize, gridUnit, smallSpacing, textScale, reduceSpacing) {
    var s = textScale === undefined ? 1 : textScale
    var units = reduceSpacing ? 2 : 3
    return iconSize + (gridUnit * units + smallSpacing * 2) * s
}

// Columns that fit across width at the given cell width, never fewer than
// minColumns. Shared by the app grid (min 3) and the category grid (min 1)
// so the "how many fit" rule lives in one tested place. A non-positive
// width or cell width falls back to minColumns rather than yielding 0/NaN.
function columnsForWidth(width, cellWidth, minColumns) {
    if (width <= 0 || cellWidth <= 0)
        return minColumns
    // The popup is seeded to fit exactly N cells (estCellWidth * columns), but
    // integer pixel-snapping of the window width can leave the grid a fraction
    // of a pixel under N * cellWidth, which would floor to N-1 and silently drop
    // a column versus the configured count. Absorb that rounding with a small
    // fractional tolerance; gaining a real column still needs ~a full cell more.
    return Math.max(minColumns, Math.floor(width / cellWidth + 0.02))
}

// Height of the Recently Used row as RecentAppsHeader lays it out: its
// title, the row of cells, a divider, the grid's own title below it and a
// small gap, spaced by @p m.spacing. @p m: { cellHeight, titleHeight,
// dividerHeight, spacing, titles (section titles shown), gridTitle (the
// title below the row shown) }
function recentsRowHeight(m) {
    var titles = m.titles ? (m.gridTitle ? 2 : 1) : 0
    var parts = 3 + titles
    return m.cellHeight + m.dividerHeight + m.spacing + titles * m.titleHeight + m.spacing * (parts - 1)
}

// Height of the category sections' first title as CategoryGridView lays it
// out: the title, a small gap below it, and a large one above it under the
// Recently Used row. @p m: { titleHeight, smallSpacing, largeSpacing,
// belowRecents }
function firstSectionTitleHeight(m) {
    return m.titleHeight + m.smallSpacing + (m.belowRecents ? m.largeSpacing : 0)
}

// What the launcher adds to the rows the settings set, so that no title
// takes a row's place: the rows set are the rows shown, the Recently Used
// row among them, and its titles, divider and gaps come on top, as does
// the category sections' first title. With the recents on the Favorites
// tab (and its "Favorites" title below them) the sections are another tab:
// the taller of the two. From the settings, not from what shows, so the
// window keeps its size from tab to tab.
// @p m: { recents (the row is on), recentsOnFavorites, sections, titles,
// cellHeight, titleHeight, dividerHeight, smallSpacing, largeSpacing }
function rowsChrome(m) {
    var recents = m.recents ? recentsRowHeight({
        cellHeight: m.cellHeight, titleHeight: m.titleHeight, dividerHeight: m.dividerHeight,
        spacing: m.smallSpacing, titles: m.titles, gridTitle: !m.sections || m.recentsOnFavorites
    }) - m.cellHeight : 0
    var title = m.sections ? firstSectionTitleHeight({
        titleHeight: m.titleHeight, smallSpacing: m.smallSpacing, largeSpacing: m.largeSpacing,
        belowRecents: m.recents && !m.recentsOnFavorites
    }) : 0
    return m.recents && m.recentsOnFavorites ? Math.max(recents, title) : recents + title
}
