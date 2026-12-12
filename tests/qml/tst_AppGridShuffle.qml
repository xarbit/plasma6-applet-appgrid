/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Shuffle (a hover animation) swaps icons by grid index. When the rows
    change - another category, tab or sort - the swaps would show on other
    apps, so they are dropped.
*/
import QtQuick
import QtTest
import "../../package/contents/ui/views"

TestCase {
    id: testCase
    name: "AppGridShuffle"
    when: windowShown

    ListModel {
        id: rows
        ListElement { name: "A" }
        ListElement { name: "B" }
        ListElement { name: "C" }
    }

    Component {
        id: gridComp
        AppGridView {
            width: 300; height: 300
            model: rows
            hoverAnimation: 0
            shadowEnabled: false
            sortFavoritesAlphabetically: false
        }
    }

    function test_swapsDropWhenRowsChange() {
        const grid = createTemporaryObject(gridComp, testCase.parent)
        verify(grid, "AppGridView created")
        grid.applySwap(0, 1, "icon-a", "icon-b")
        compare(Object.keys(grid.iconSwaps).length, 2)
        rows.remove(2)
        compare(Object.keys(grid.iconSwaps).length, 0, "a removed row drops the swaps")

        grid.applySwap(0, 1, "icon-a", "icon-b")
        rows.move(0, 1, 1)
        compare(Object.keys(grid.iconSwaps).length, 0, "a reorder drops the swaps")
    }
}
