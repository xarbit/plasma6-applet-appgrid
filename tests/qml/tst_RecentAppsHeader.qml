/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The recents row (#216): one row, most recent first. With no number chosen
    it shows as many as fit and does not scroll; with one it shows that many,
    and scrolls sideways - arrows at its edges, following the keyboard
    cursor - when they do not fit.
*/

import QtQuick
import QtQuick.Window
import QtTest
import org.kde.kirigami as Kirigami

import "../../package/contents/ui/widgets"
import "../../package/contents/ui/controllers"
import "../../package/contents/ui/js/gridmetrics.js" as GridMetrics

TestCase {
    id: testCase
    name: "RecentAppsHeader"
    when: windowShown

    // TestCase itself is not visible: a window of its own.
    Window {
        width: 520
        height: 300
        visible: true
        Item {
            id: stage
            anchors.fill: parent
        }
    }

    ListModel {
        id: twelve
        Component.onCompleted: {
            for (let i = 0; i < 12; ++i)
                append({ storageId: "app-" + i + ".desktop", name: "App " + i, iconName: "user-trash",
                         genericName: "", comment: "", installSource: "", desktopFile: "" })
        }
    }

    // What RecentAppsModel gives for a chosen 4: it cuts to the limit.
    ListModel {
        id: four
        Component.onCompleted: {
            for (let i = 0; i < 4; ++i)
                append({ storageId: "app-" + i + ".desktop", name: "App " + i, iconName: "user-trash",
                         genericName: "", comment: "", installSource: "", desktopFile: "" })
        }
    }

    CellStyle { id: look }

    Component {
        id: headerComponent
        RecentAppsHeader {
            width: 500
            cellWidth: 100
            cellHeight: 100
            cellStyle: look
            recentApps: twelve
        }
    }

    function make(props) {
        return createTemporaryObject(headerComponent, stage, props || {})
    }

    // "Show section titles" off: no "Recently Used", no "All Apps" or
    // "Favorites" under the row - the row lower by them; on, both shown.
    CellStyle { id: untitled; showSectionTitles: false }
    function test_theTitlesFollowTheSetting() {
        const titled = make()
        const bare = make({ cellStyle: untitled })
        waitForRendering(bare)
        verify(findChild(titled, "recentsTitle").visible)
        verify(findChild(titled, "gridTitle").visible)
        verify(!findChild(bare, "recentsTitle").visible)
        verify(!findChild(bare, "gridTitle").visible)
        verify(bare.implicitHeight < titled.implicitHeight, bare.implicitHeight + " vs " + titled.implicitHeight)
        // The sections hide the one under the row in any case.
        verify(!findChild(make({ hideBottomLabel: true }), "gridTitle").visible)
    }

    // The menu key on a highlighted recent opens its context menu, as a
    // right click does.
    SignalSpy { id: recentMenuSpy; signalName: "contextMenuRequested" }
    function test_theMenuKeysWayToARecentsMenu() {
        const header = make({ chosenCount: 4, recentApps: four })
        recentMenuSpy.target = header
        recentMenuSpy.clear()
        waitForRendering(header)
        verify(header.openMenuAt(2))
        compare(recentMenuSpy.count, 1)
        compare(recentMenuSpy.signalArguments[0][0], "app-2.desktop")
        verify(!header.openMenuAt(9), "no recent there")
        compare(recentMenuSpy.count, 1)
    }

    // A recent that is the range anchor draws the ring the grid's cells
    // draw.
    function test_theAnchorRecentDrawsItsRing() {
        const header = make({ chosenCount: 4, recentApps: four, multiSelectActive: true,
                              anchorSid: "app-2.desktop" })
        const row = findChild(header, "recentRow")
        tryVerify(() => row.itemAtIndex(2) !== null)
        const icon = d => d.children.find(c => c.hasOwnProperty("selectionAnchor"))
        verify(icon(row.itemAtIndex(2)).selectionAnchor)
        verify(!icon(row.itemAtIndex(1)).selectionAnchor)
    }

    function test_automaticShowsWhatFitsAndDoesNotScroll() {
        const header = make({ chosenCount: 0 })
        compare(header.fitCount, 5)
        compare(header.reachableCount, 5)
        verify(!header.scrollable)
        verify(!findChild(header, "recentRow").interactive)
        verify(!findChild(header, "recentScrollRight").visible)
    }

    function test_aChosenNumberThatFitsDoesNotScroll() {
        const header = make({ chosenCount: 4, recentApps: four })
        verify(!header.scrollable)
        compare(header.reachableCount, 4)
        verify(!findChild(header, "recentScrollRight").visible)
    }

    function test_moreThanFitsScrollsByPagesAndFollowsTheCursor() {
        const header = make({ chosenCount: 12 })
        const row = findChild(header, "recentRow")
        verify(header.scrollable)
        verify(row.interactive)
        compare(header.reachableCount, 12)
        compare(header.firstVisibleIndex, 0)
        const left = findChild(header, "recentScrollLeft")
        const right = findChild(header, "recentScrollRight")
        verify(!left.visible)
        verify(right.visible)

        // A page is what fits less one, so the edge cell stays in view.
        right.clicked()
        tryCompare(header, "firstVisibleIndex", 4)
        verify(left.visible)

        // The keyboard cursor pulls the row along.
        header.currentRecentIndex = 11
        tryVerify(() => header.firstVisibleIndex >= 7)
        tryVerify(() => !right.visible)
        header.currentRecentIndex = 0
        tryCompare(header, "firstVisibleIndex", 0)
    }

    // A sideways wheel (Shift with a wheel arrives as one) scrolls the row, by
    // half its angle in pixels, and stops at the ends; a vertical wheel is the
    // grid's.
    function test_aSidewaysWheelScrollsTheRow() {
        const header = make({ chosenCount: 12 })
        const row = findChild(header, "recentRow")
        waitForRendering(header)
        const wheel = (x, y) => mouseWheel(row, 250, 50, x, y)
        const start = row.originX

        wheel(0, -120)
        wait(Kirigami.Units.longDuration * 2)
        compare(row.contentX, start, "a vertical wheel")

        wheel(-120, 0)
        tryCompare(row, "contentX", start + 60)
        wheel(120, 0)
        tryCompare(row, "contentX", start)
        wheel(120, 0)
        wait(Kirigami.Units.longDuration * 2)
        compare(row.contentX, start, "not before the first")
        wheel(-12000, 0)
        tryCompare(row, "contentX", start + row.contentWidth - row.width)
    }

    // A list with a name for a screen reader, as every other list.
    function test_theRowIsANamedList() {
        const header = make()
        const row = findChild(header, "recentRow")
        verify(row)
        compare(row.Accessible.role, Accessible.List)
        compare(row.Accessible.name, "Recently Used")
    }

    // The panel sizes the launcher by the row's height before it is made
    // (GridMetrics.recentsRowHeight): the two agree, with the titles or
    // without, with the grid's title below the row or not (the category
    // sections).
    function test_thePanelsHeightForTheRowIsItsOwn_data() {
        return [
            { tag: "titles", titled: true, gridTitle: true },
            { tag: "no grid title", titled: true, gridTitle: false },
            { tag: "no titles", titled: false, gridTitle: true }
        ]
    }
    function test_thePanelsHeightForTheRowIsItsOwn(data) {
        const header = make({ cellStyle: data.titled ? look : untitled, hideBottomLabel: !data.gridTitle })
        waitForRendering(header)
        const expected = GridMetrics.recentsRowHeight({
            cellHeight: 100,
            titleHeight: findChild(header, "recentsTitle").implicitHeight,
            dividerHeight: findChild(header, "recentsDivider").implicitHeight,
            spacing: header.spacing,
            titles: data.titled,
            gridTitle: data.gridTitle
        })
        compare(header.implicitHeight, expected)
    }
}
