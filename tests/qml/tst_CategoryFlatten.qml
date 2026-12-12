/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Coverage for categoryflatten.js — flattening grouped apps into the nav list
    plus the prefix-sum section starts, and the inverse flat-index -> section
    lookup. Locks the perf-sensitive algorithm (boundaries, empty sections).
*/

import QtQuick
import QtTest
import "categoryflatten.js" as CategoryFlatten

TestCase {
    name: "CategoryFlatten"

    // --- flatten ---

    function test_flattenConcatsAndPrefixSums() {
        const r = CategoryFlatten.flatten([
            { category: "A", apps: [1, 2] },
            { category: "B", apps: [3, 4, 5] },
        ])
        compare(r.flatApps.join(","), "1,2,3,4,5")
        compare(r.sectionStartIndices.join(","), "0,2")
    }

    function test_flattenSingleSection() {
        const r = CategoryFlatten.flatten([{ category: "A", apps: [1, 2, 3] }])
        compare(r.flatApps.length, 3)
        compare(r.sectionStartIndices.join(","), "0")
    }

    function test_flattenEmptyInput() {
        const r = CategoryFlatten.flatten([])
        compare(r.flatApps.length, 0)
        compare(r.sectionStartIndices.length, 0)
    }

    function test_flattenNullInput() {
        const r = CategoryFlatten.flatten(null)
        compare(r.flatApps.length, 0)
        compare(r.sectionStartIndices.length, 0)
    }

    function test_flattenTreatsAbsentAppsKeyAsEmpty() {
        // A group object with no `apps` key at all → treated as an empty
        // section (apps || []), not a crash.
        const r = CategoryFlatten.flatten([
            { category: "A", apps: [1] },
            { category: "B" },
            { category: "C", apps: [2] },
        ])
        compare(r.flatApps.join(","), "1,2")
        compare(r.sectionStartIndices.join(","), "0,1,1")
    }

    function test_flattenEmptySectionInMiddle() {
        // An empty middle section repeats the running offset as its start.
        const r = CategoryFlatten.flatten([
            { category: "A", apps: [1] },
            { category: "B", apps: [] },
            { category: "C", apps: [2, 3] },
        ])
        compare(r.flatApps.join(","), "1,2,3")
        compare(r.sectionStartIndices.join(","), "0,1,1")
    }

    // --- sectionForFlatIndex ---

    function test_sectionLookupAtBoundaries() {
        const starts = [0, 2, 5]
        compare(CategoryFlatten.sectionForFlatIndex(0, starts), 0)
        compare(CategoryFlatten.sectionForFlatIndex(1, starts), 0)
        compare(CategoryFlatten.sectionForFlatIndex(2, starts), 1)  // section boundary
        compare(CategoryFlatten.sectionForFlatIndex(4, starts), 1)
        compare(CategoryFlatten.sectionForFlatIndex(5, starts), 2)  // section boundary
        compare(CategoryFlatten.sectionForFlatIndex(9, starts), 2)
    }

    function test_sectionLookupSkipsEmptySection() {
        // starts [0,1,1]: section 1 is empty, so flat index 1 belongs to 2.
        const starts = [0, 1, 1]
        compare(CategoryFlatten.sectionForFlatIndex(0, starts), 0)
        compare(CategoryFlatten.sectionForFlatIndex(1, starts), 2)
    }

    function test_sectionLookupNegativeIsMinusOne() {
        compare(CategoryFlatten.sectionForFlatIndex(-1, [0, 2]), -1)
    }

    function test_sectionLookupEmptyStartsIsMinusOne() {
        compare(CategoryFlatten.sectionForFlatIndex(0, []), -1)
    }

    // Up/Down in the By Category grid move by section, row and column: each
    // section starts a new row. Sections A=2, B=2, C=8 apps, 6 columns:
    //   A: 0 1        B: 2 3        C: 4 5 6 7 8 9
    //                                  10 11
    readonly property var starts: [0, 2, 4]
    readonly property int total: 12

    function test_verticalTarget_data() {
        return [
            { tag: "down A0 -> B0", from: 0, down: true, to: 2 },
            { tag: "down B0 -> C0", from: 2, down: true, to: 4 },
            { tag: "down C0 -> C6", from: 4, down: true, to: 10 },
            { tag: "down C3 -> last of short row", from: 7, down: true, to: 11 },
            { tag: "down last row stays", from: 11, down: true, to: 11 },
            { tag: "up B1 -> A1", from: 3, down: false, to: 1 },
            { tag: "up C1 -> B1", from: 5, down: false, to: 3 },
            { tag: "up C7 -> C1", from: 11, down: false, to: 5 },
            { tag: "up A1 leaves the grid", from: 1, down: false, to: -1 },
            { tag: "up C5 -> last of B", from: 9, down: false, to: 3 },
        ]
    }

    function test_verticalTarget(data) {
        compare(CategoryFlatten.verticalTarget(data.from, starts, total, 6, data.down), data.to)
    }

    function test_verticalTargetSkipsEmptySections() {
        // A=2, B empty, C=3, 6 columns: down from A0 goes to C0.
        compare(CategoryFlatten.verticalTarget(0, [0, 2, 2], 5, 6, true), 2)
        compare(CategoryFlatten.verticalTarget(2, [0, 2, 2], 5, 6, false), 0)
    }
}
