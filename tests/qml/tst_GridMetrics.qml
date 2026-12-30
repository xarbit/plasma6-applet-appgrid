/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Coverage for gridmetrics.js — the labelled grid-cell height shared by
    AppGridView, the category grid, and GridPanel's pre-layout estimate. If
    these consumers ever disagree the bottom row clips, so the formula's
    coefficients are pinned here as the single source of truth.
*/

import QtQuick
import QtTest
import "../../package/contents/ui/js/gridmetrics.js" as GridMetrics

TestCase {
    name: "GridMetrics"

    // --- absolute value: icon + 3 line-units + 2 spacings ---

    function test_labelledCellHeightSumsParts() {
        // 32 + 10*3 + 4*2 = 70
        compare(GridMetrics.labelledCellHeight(32, 10, 4), 70)
    }

    // --- textScale: only the overhead scales, the icon is untouched ---

    function test_textScaleScalesOverheadOnly() {
        // 32 + (10*3 + 4*2) * 0.5 = 32 + 19 = 51
        compare(GridMetrics.labelledCellHeight(32, 10, 4, 0.5), 51)
    }

    function test_textScaleDefaultsToOne() {
        compare(GridMetrics.labelledCellHeight(32, 10, 4),
                GridMetrics.labelledCellHeight(32, 10, 4, 1))
    }

    function test_widthTracksScaledHeight() {
        compare(GridMetrics.labelledCellWidth(48, 18, 4, 0.8),
                GridMetrics.labelledCellHeight(48, 18, 4, 0.8))
    }

    // --- coefficient locks: each input weighted exactly as documented ---

    function test_iconWeightedByOne() {
        const base = GridMetrics.labelledCellHeight(32, 10, 4)
        compare(GridMetrics.labelledCellHeight(33, 10, 4) - base, 1)
    }

    function test_gridUnitWeightedByThree() {
        const base = GridMetrics.labelledCellHeight(32, 10, 4)
        compare(GridMetrics.labelledCellHeight(32, 11, 4) - base, 3)
    }

    function test_smallSpacingWeightedByTwo() {
        const base = GridMetrics.labelledCellHeight(32, 10, 4)
        compare(GridMetrics.labelledCellHeight(32, 10, 5) - base, 2)
    }

    // --- square cells: width tracks height so labels get the full width (#177) ---

    function test_labelledCellIsSquare() {
        compare(GridMetrics.labelledCellWidth(64, 18, 4),
                GridMetrics.labelledCellHeight(64, 18, 4),
                "labelled cells must be square or long names orphan")
    }

    function test_labelledCellWidthSumsParts() {
        // 32 + 10*3 + 4*2 = 70
        compare(GridMetrics.labelledCellWidth(32, 10, 4), 70)
    }

    // --- reduceGridSpacing: narrower width (one gridUnit less), height unchanged ---

    function test_reduceGridSpacingTrimsOneGridUnit() {
        // square 64 + (18*3 + 4*2) = 126; reduced 64 + (18*2 + 4*2) = 108.
        compare(GridMetrics.labelledCellWidth(64, 18, 4, 1, true), 108)
        compare(GridMetrics.labelledCellWidth(64, 18, 4, 1, false)
                - GridMetrics.labelledCellWidth(64, 18, 4, 1, true), 18)
    }

    function test_reduceGridSpacingLeavesHeightUntouched() {
        // Only width is affected; the row height keeps its two-line budget.
        compare(GridMetrics.labelledCellHeight(64, 18, 4, 1), 126)
    }

    // --- columnsForWidth: how many cells fit, floored at a minimum ---

    function test_columnsFloorsToWholeCells() {
        // 650 / 126 = 5.15 → 5
        compare(GridMetrics.columnsForWidth(650, 126, 3), 5)
    }

    function test_columnsHonoursMinimum() {
        // 200 / 126 = 1.58 → 1, raised to the floor of 3
        compare(GridMetrics.columnsForWidth(200, 126, 3), 3)
    }

    function test_columnsZeroWidthFallsBackToMinimum() {
        compare(GridMetrics.columnsForWidth(0, 126, 1), 1)
    }

    function test_columnsZeroCellWidthFallsBackToMinimum() {
        compare(GridMetrics.columnsForWidth(650, 0, 3), 3)
    }

    function test_columnsAbsorbSubPixelRounding_data() {
        return [
            // A width seeded for exactly N cells but snapped a fraction under
            // must still yield N, not N-1 (the "set 5, get 4" regression).
            { tag: "5 cells, 0.6px short", width: 5 * 126 - 0.6, cell: 126, min: 3, cols: 5 },
            { tag: "6 cells, 1px short",   width: 6 * 126 - 1.0, cell: 126, min: 3, cols: 6 },
            { tag: "exactly 5 cells",      width: 5 * 126,       cell: 126, min: 3, cols: 5 },
        ]
    }

    function test_columnsAbsorbSubPixelRounding(d) {
        compare(GridMetrics.columnsForWidth(d.width, d.cell, d.min), d.cols)
    }

    function test_columnsDoNotFalselyGainColumn() {
        // A genuine ~half cell of extra width must NOT round up to an extra column.
        compare(GridMetrics.columnsForWidth(5 * 126 + 60, 126, 3), 5)
    }

    // The Recently Used row: title, cells, divider, the grid's title, a
    // gap, each spaced; without the titles, only cells, divider and gap.
    function test_recentsRowHeightSumsItsParts() {
        const m = { cellHeight: 100, titleHeight: 20, dividerHeight: 1, spacing: 4, titles: true, gridTitle: true }
        compare(GridMetrics.recentsRowHeight(m), 100 + 1 + 4 + 20 + 20 + 4 * 4)
        m.gridTitle = false
        compare(GridMetrics.recentsRowHeight(m), 100 + 1 + 4 + 20 + 4 * 3)
        m.titles = false
        compare(GridMetrics.recentsRowHeight(m), 100 + 1 + 4 + 4 * 2)
    }

    // The sections' first title: the title and its gap, more above it under
    // the Recently Used row.
    function test_firstSectionTitleHeight() {
        const m = { titleHeight: 20, smallSpacing: 4, largeSpacing: 8, belowRecents: false }
        compare(GridMetrics.firstSectionTitleHeight(m), 24)
        m.belowRecents = true
        compare(GridMetrics.firstSectionTitleHeight(m), 32)
    }

    // On top of the rows: the recents' titles, divider and gaps; in the
    // sections their first title, under the recents with a larger gap; the
    // recents on the Favorites tab and the sections being two tabs, the
    // taller of the two.
    function test_rowsChrome() {
        const m = { recents: false, recentsOnFavorites: false, sections: false, titles: true,
                    cellHeight: 100, titleHeight: 20, dividerHeight: 1, smallSpacing: 4, largeSpacing: 8 }
        compare(GridMetrics.rowsChrome(m), 0, "nothing on top")
        m.sections = true
        compare(GridMetrics.rowsChrome(m), 24, "the first title")
        m.recents = true
        compare(GridMetrics.rowsChrome(m), (1 + 4 + 20 + 4 * 3) + (20 + 4 + 8), "the row's title, then the first title below it")
        m.sections = false
        compare(GridMetrics.rowsChrome(m), 1 + 4 + 40 + 4 * 4, "the row's title and the grid's")
        m.titles = false
        compare(GridMetrics.rowsChrome(m), 1 + 4 + 4 * 2, "no titles: divider and gaps")
        m.titles = true
        m.sections = true
        m.recentsOnFavorites = true
        compare(GridMetrics.rowsChrome(m), Math.max(1 + 4 + 40 + 4 * 4, 24), "Favorites with its title, or the sections")
    }
}
