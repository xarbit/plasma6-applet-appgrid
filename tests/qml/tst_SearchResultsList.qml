/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    SearchResultsList snaps the highlight to the best match when the query
    changes — but not when runner results arrive later for the same query,
    or Enter launches a row the user never chose.
*/

import QtQuick
import QtTest
import org.kde.plasma.components as PlasmaComponents

TestCase {
    id: testCase
    name: "SearchResultsList"
    when: windowShown
    width: 400
    height: 600

    PlasmaComponents.TextField { id: field }

    ListModel { id: results }
    // Brought up to date like the search model: in place. From main.cpp.
    readonly property var rebuilding: rebuildingModel

    function row(name) {
        return { name: name, subtext: "", iconName: "", resultType: "app",
                 sourceIndex: 0, category: "", installSource: "" }
    }

    function make(model) {
        var c = Qt.createComponent("../../package/contents/ui/views/SearchResultsList.qml")
        verify(c.status === Component.Ready, "SearchResultsList load error: " + c.errorString())
        var cs = Qt.createComponent("../../package/contents/ui/controllers/CellStyle.qml")
        verify(cs.status === Component.Ready, "CellStyle load error: " + cs.errorString())
        var style = cs.createObject(testCase)
        var obj = c.createObject(testCase, { width: 400, height: 600, searchField: field,
                                             model: model || results, cellStyle: style })
        verify(obj !== null)
        return obj
    }

    // ItemViews apply model changes on the next polish, which is when
    // countChanged fires.
    function settle(list) {
        list.forceLayout()
        waitForPolish(list)
    }

    function cleanup() {
        rebuilding.rebuild([])
        results.clear()
        field.text = ""
    }

    // A stand-in for the launcher's DragSource: what a row hands it.
    QtObject {
        id: dragStub
        property var begun: []
        property int ended: 0
        function beginDrag(item, icon, mime, handler) { begun = begun.concat([mime["text/uri-list"][0].toString()]) }
        function endDrag() { ended++ }
    }

    // An app result drags out like a tile: its .desktop file, to a panel or
    // the desktop (owner, 2026-12-25). Up the list too, which a mouse
    // never scrolls.
    function test_anAppResultDragsItsDesktopFileOut() {
        const list = make()
        list.parent = testCase.parent
        list.dragSource = dragStub
        dragStub.begun = []
        const r = row("Kate")
        r.storageId = "org.kde.kate.desktop"
        r.desktopFile = "/apps/kate.desktop"
        results.append(r)
        results.append(row("No file"))
        settle(list)
        const kate = list.itemAtIndex(0)
        mousePress(kate, 40, 10)
        for (let i = 1; i <= 8; i++)
            mouseMove(kate, 40 + i * 2, 10 + i * 6)
        tryCompare(dragStub, "begun", ["file:///apps/kate.desktop"])
        mouseRelease(kate, 56, 58)
        tryVerify(() => dragStub.ended > 0)
        // A row without one has nothing to drag.
        const other = list.itemAtIndex(1)
        mousePress(other, 40, 10)
        for (let j = 1; j <= 8; j++)
            mouseMove(other, 40 + j * 6, 10)
        mouseRelease(other, 88, 10)
        compare(dragStub.begun.length, 1)
        // The pointer off the rows: the next test finds none hovered.
        mouseMove(list, 390, 590)
        list.destroy()
    }

    // The current result's star and menu, from the keyboard (review
    // 2026-12-13, F1-04).
    QtObject {
        id: favoritesStub
        property var toggled: []
        function isFavorite(id) { return false }
        function toggleFavorite(id) { toggled = toggled.concat([id]) }
    }
    SignalSpy { id: menuSpy; signalName: "contextMenuRequested" }

    // The icon and the buttons can be left out (owner, 2026-12-21); the row
    // gets as low as its text.
    function test_iconsAndButtonsAreOptional() {
        const list = make()
        list.parent = testCase.parent // the test case itself is not visible
        list.favoritesManager = favoritesStub
        const r = row("Kate")
        r.storageId = "org.kde.kate.desktop"
        results.append(r)
        settle(list)
        const part = name => findChild(list.itemAtIndex(0), name)
        verify(part("resultIcon").visible && part("resultActions").visible)
        const high = list.itemAtIndex(0).height
        list.showActions = false
        verify(!part("resultActions").visible)
        list.showIcons = false
        verify(!part("resultIcon").visible)
        settle(list)
        tryVerify(() => list.itemAtIndex(0) !== null && list.itemAtIndex(0).height < high)
        list.destroy()
    }

    function test_theCurrentResultsActionsFromTheKeyboard() {
        var list = make()
        list.favoritesManager = favoritesStub
        favoritesStub.toggled = []
        menuSpy.target = list
        menuSpy.clear()
        var r = row("Kate")
        r.storageId = "org.kde.kate.desktop"
        r.desktopFile = "/apps/kate.desktop"
        results.append(r)
        settle(list)
        list.choose(0)
        list.toggleCurrentFavorite()
        compare(favoritesStub.toggled, ["applications:org.kde.kate.desktop"])
        list.openCurrentMenu()
        compare(menuSpy.count, 1)
        compare(menuSpy.signalArguments[0][1], "org.kde.kate.desktop")
        list.destroy()
    }

    // A runner's category is a section title shown as written: markup in it
    // is not read.
    // A finger's tap launches the result and opens no menu: a touch point
    // has no buttons, and the right-button TapHandler took it too.
    SignalSpy { id: launchSpy; signalName: "launched" }
    function test_aTouchTapLaunchesWithoutAMenu() {
        var list = make()
        list.parent = testCase.parent // a window, for the touch events
        var r = row("Kate")
        r.storageId = "org.kde.kate.desktop"
        results.append(r)
        settle(list)
        launchSpy.target = list
        launchSpy.clear()
        menuSpy.target = list
        menuSpy.clear()
        const item = list.itemAtIndex(0)
        const seq = touchEvent(item)
        seq.press(0, item, 20, item.height / 2).commit()
        seq.release(0, item, 20, item.height / 2).commit()
        tryCompare(launchSpy, "count", 1)
        wait(50)
        compare(menuSpy.count, 0, "no menu from a tap")
        list.destroy()
    }

    // A finger held on a result opens its menu - the only way there with
    // the row's buttons switched off - and the result is not launched.
    function test_aTouchHoldOpensTheMenu() {
        var list = make()
        list.parent = testCase.parent
        var r = row("Kate")
        r.storageId = "org.kde.kate.desktop"
        results.append(r)
        settle(list)
        launchSpy.target = list
        launchSpy.clear()
        menuSpy.target = list
        menuSpy.clear()
        const item = list.itemAtIndex(0)
        const seq = touchEvent(item)
        seq.press(0, item, 20, item.height / 2).commit()
        tryCompare(menuSpy, "count", 1, Qt.styleHints.mousePressAndHoldInterval + 2000, "the menu")
        seq.release(0, item, 20, item.height / 2).commit()
        wait(50)
        compare(launchSpy.count, 0, "not launched")
        list.destroy()
    }

    // A screen reader hears one message per result, not glued fragments.
    function test_aResultsAccessibleNameIsOneMessage() {
        var list = make()
        var r = row("Kate")
        r.isHidden = true
        r.shortcutNumber = 3
        results.append(r)
        settle(list)
        compare(list.itemAtIndex(0).Accessible.name, "Alt+3: Kate (hidden)")
        list.destroy()
    }

    // A hidden app's row: its icon dimmed, its name as secondary text - not
    // the whole row at 0.55 and its subtext 0.7 again, too faint to read
    // (review 2026-12-27, Z2-DS).
    function test_aHiddenResultStaysReadable() {
        var list = make()
        var r = row("Kate")
        r.isHidden = true
        results.append(r)
        settle(list)
        const item = list.itemAtIndex(0)
        compare(item.contentItem.opacity, 1, "the row itself is not dimmed")
        compare(findChild(item, "resultIcon").opacity, 0.55, "the icon is")
        compare(findChild(item, "resultName").opacity, 0.7, "the name as secondary text")
        list.destroy()
    }

    function test_lateResultsKeepTheSelection() {
        var list = make()
        field.text = "fire"
        results.append(row("Firefox"))
        settle(list)
        results.append(row("Firewall"))
        settle(list)
        results.append(row("Firejail"))
        settle(list)
        compare(list.currentIndex, 0, "a new query snaps to the top")

        list.choose(2)
        results.append(row("firefox bookmark"))   // a runner result arrives
        settle(list)
        compare(list.currentIndex, 2, "the chosen row stays chosen")
        list.destroy()
    }

    // QA 2026-12-14, QA2: starring a result re-ranks it, and the model
    // rebuilds from scratch. The selection stays on the result, not on the
    // row index (the next star or Enter hit the result moved into it).
    function test_aRebuildKeepsTheSelectedResult() {
        var list = make(rebuilding)
        field.text = "browser"
        var db = row("DB Browser"); db.storageId = "sqlitebrowser.desktop"
        var eco = row("Ecosia Browser"); eco.storageId = "ecosia.desktop"
        rebuilding.rebuild([db, eco])
        settle(list)
        list.choose(1) // Ecosia, then starred: it ranks first
        rebuilding.rebuild([eco, db])
        settle(list)
        compare(list.currentIndex, 0, "still Ecosia")
        compare(rebuilding.get(list.currentIndex).storageId, "ecosia.desktop")
        list.destroy()
    }

    // Typing on, the rows stay and are filled anew: built again for each key,
    // the field stood still for 55 ms. Their section headers follow, and a
    // new query starts at the top.
    function test_rowsAreFilledAnewNotBuilt() {
        function rows(names, section) {
            return names.map(name => { const r = row(name); r.section = section; return r })
        }
        const list = make(rebuilding)
        field.text = "a"
        const many = []
        for (let i = 0; i < 40; ++i)
            many.push("App " + i)
        rebuilding.rebuild(rows(many, "Applications"))
        settle(list)
        const first = list.itemAtIndex(0)
        const second = list.itemAtIndex(1)
        list.contentY += 20

        field.text = "ab"
        rebuilding.rebuild(rows(["Calc"], "Applications").concat(rows(many.slice(0, 30), "Files")))
        settle(list)
        compare(list.count, 31)
        verify(list.itemAtIndex(0) === first && list.itemAtIndex(1) === second, "the same rows")
        compare(first.model.name, "Calc")
        compare(second.model.name, "App 0")
        compare(first.ListView.section, "Applications")
        compare(second.ListView.section, "Files")
        compare(second.ListView.previousSection, "Applications")
        compare(list.contentY, list.originY, "at the top")
        const headers = list.contentItem.children.filter(c => c.section === c.text && c.section !== undefined)
        verify(headers.some(h => h.section === "Files"), "its header is drawn")
        list.destroy()
    }

    // Pressed on one result and let go on another that took its row: nothing
    // starts.
    function test_aClickIsForTheResultItWasPressedOn() {
        const list = make(rebuilding)
        list.parent = testCase.parent // a window, for the pointer
        field.text = "k"
        const kate = row("Kate"); kate.storageId = "kate.desktop"
        const other = row("KWrite"); other.storageId = "kwrite.desktop"
        rebuilding.rebuild([kate])
        settle(list)
        launchSpy.target = list
        launchSpy.clear()
        const item = list.itemAtIndex(0)
        mousePress(item)
        rebuilding.rebuild([other])
        mouseRelease(item)
        compare(launchSpy.count, 0)
        mouseClick(item)
        compare(launchSpy.count, 1)
        launchSpy.target = null
        list.destroy()
    }

    // A row's star and menu are buttons only where the pointer or the
    // keyboard is: elsewhere their icon, which a finger still taps. A Plasma
    // ToolButton on every row held 1.5 MB in twelve (docs/memory.md).
    function test_theActionsAreButtonsOnlyInReach() {
        const list = make()
        list.parent = testCase.parent // a window, for the pointer
        list.favoritesManager = favoritesStub
        favoritesStub.toggled = []
        field.text = "k"
        for (const name of ["Kate", "KWrite"]) {
            const r = row(name)
            r.storageId = name.toLowerCase() + ".desktop"
            results.append(r)
        }
        settle(list)
        const button = row => findChild(findChild(list.itemAtIndex(row), "favoriteAction"), "actionButton")
        compare(list.currentIndex, 0)
        tryCompare(button(0), "active", true)
        compare(button(1).active, false, "a button on a row out of reach")
        // A tap on the icon of a row out of reach is the action.
        const star = findChild(list.itemAtIndex(1), "favoriteAction")
        mouseClick(star)
        compare(favoritesStub.toggled, ["applications:kwrite.desktop"])
        list.destroy()
    }

    // QA 2026-12-14, QA12: the top row the list picked by itself is no
    // choice of the user's. Later results ranking above it leave the
    // selection on the top, not on that result further down.
    function test_theTopPickStaysOnTop() {
        var list = make(rebuilding)
        field.text = "t"
        var a = row("Tab"); a.storageId = "a.desktop"
        var b = row("Tub"); b.storageId = "b.desktop"
        var c = row("T"); c.storageId = "c.desktop"
        rebuilding.rebuild([a, b])
        settle(list)
        compare(list.currentIndex, 0)
        rebuilding.rebuild([c, a, b])
        settle(list)
        compare(list.currentIndex, 0, "still the top")
        // Starring the top result is a choice: it stays on that result.
        list.favoritesManager = favoritesStub
        list.toggleCurrentFavorite()
        rebuilding.rebuild([a, c, b])
        settle(list)
        compare(rebuilding.get(list.currentIndex).storageId, "c.desktop", "the starred one")
        list.destroy()
    }

    // A runner result has no storage id: its name and category say which.
    function test_aRebuildKeepsTheSelectedRunnerResult() {
        var list = make(rebuilding)
        field.text = "2+2"
        var calc = row("4"); calc.category = "Calculator"
        var file = row("2+2.txt"); file.category = "Files"
        rebuilding.rebuild([file, calc])
        settle(list)
        list.choose(1)
        rebuilding.rebuild([calc, file])
        settle(list)
        compare(list.currentIndex, 0)
        list.destroy()
    }

    // The selected result is gone after the rebuild: the list's own rule
    // holds, and no other result is picked for the user.
    function test_aRebuildWithoutTheResultKeepsTheIndex() {
        var list = make(rebuilding)
        field.text = "browser"
        var a = row("A"); a.storageId = "a.desktop"
        var b = row("B"); b.storageId = "b.desktop"
        var c = row("C"); c.storageId = "c.desktop"
        rebuilding.rebuild([a, b])
        settle(list)
        list.choose(1)
        rebuilding.rebuild([c, a])
        settle(list)
        compare(list.currentIndex, 1)
        list.destroy()
    }

    function test_newQuerySnapsToTop() {
        var list = make()
        field.text = "fire"
        results.append(row("Firefox"))
        settle(list)
        results.append(row("Firewall"))
        settle(list)
        list.choose(1)

        field.text = "firew"
        results.clear()
        settle(list)
        results.append(row("Firewall"))
        settle(list)
        compare(list.currentIndex, 0, "a changed query snaps to the best match")
        list.destroy()
    }

    // The hover gate's position cache must not outlive a query: from a
    // stale position, the first pointChanged of rows filling in under a
    // resting cursor would claim the highlight (Enter would launch the row
    // under the mouse, not the best match).
    function test_newQueryResetsTheHoverGate() {
        var list = make()
        const gate = findChild(list, "hoverGate")
        verify(gate, "the hover gate")
        field.text = "fire"
        results.append(row("Firefox"))
        settle(list)
        gate.lastHoverPos = Qt.point(40, 40)

        field.text = "kate"
        results.clear()
        settle(list)
        results.append(row("Kate"))
        settle(list)
        compare(gate.lastHoverPos.x, -1, "a new query starts the hover gate afresh")
        list.destroy()
    }

    function test_shrinkingListClampsTheSelection() {
        var list = make()
        field.text = "fire"
        results.append(row("Firefox"))
        settle(list)
        results.append(row("Firewall"))
        settle(list)
        results.append(row("Firejail"))
        settle(list)
        list.choose(2)
        results.remove(2)
        settle(list)
        verify(list.currentIndex >= 0 && list.currentIndex < list.count,
               "the selection stays inside the list")
        list.destroy()
    }

    // No results, no current row; results again, the first is current.
    // "No results" waits until the runners are done: a slow one's results
    // would come in under it (review 2026-12-14, F11-GLM).
    function test_noResultsWaitsForTheRunners() {
        results.clear()
        var list = make()
        list.parent = testCase.parent // shown, so `visible` is the item's own
        settle(list)
        field.text = "zz"
        list.runnersBusy = true
        verify(!findChild(list, "noResults").visible, "not while the runners match")
        list.runnersBusy = false
        verify(findChild(list, "noResults").visible)
        // The one search rule (SearchText): blank is no search, and the
        // message quotes the text without its outer spaces (R1-DS (Z)).
        field.text = "  zz "
        compare(findChild(list, "noResults").text, "No results for \"zz\"")
        field.text = "   "
        verify(!findChild(list, "noResults").visible, "blank is no search")
        field.text = ""
    }

    function test_emptyResultsHaveNoCurrentRow() {
        var list = make()
        field.text = "fire"
        results.append(row("Firefox"))
        settle(list)
        compare(list.currentIndex, 0)
        results.clear()
        settle(list)
        compare(list.currentIndex, -1, "an empty list has no current row")
        field.text = "kate"
        results.append(row("Kate"))
        settle(list)
        compare(list.currentIndex, 0)
        list.destroy()
    }

    // Twenty results in a list @p rows rows high.
    function paged(rows) {
        const list = make()
        field.text = "a"
        for (let i = 0; i < 20; ++i)
            results.append(row("App " + i))
        settle(list)
        const h = list.itemAtIndex(0).height
        list.height = h * rows
        settle(list)
        return { list: list, h: h }
    }

    // PgDn lands on the clipped bottom row, so no result is passed over;
    // PgUp goes as far back.
    function test_pagingOntoTheClippedRow() {
        const { list, h } = paged(4.5)
        list.pageDown()
        compare(list.currentIndex, 4)
        compare(list.contentY, list.originY + 4 * h, "it is the top row now")
        list.pageDown()
        compare(list.currentIndex, 8)
        list.pageUp()
        compare(list.currentIndex, 4, "back to the previous page")
        compare(list.contentY, list.originY + 4 * h)
        // A clipped top row is the one to land on.
        list.choose(6)
        list.contentY = list.originY + 4 * h + h / 2
        list.pageUp()
        compare(list.currentIndex, 4)
        compare(list.contentY, list.originY + 4 * h)
        list.destroy()
    }

    // A bottom row that fits whole is stepped past.
    function test_pageDownStepsPastAWholeRow() {
        const { list, h } = paged(4)
        list.pageDown()
        compare(list.currentIndex, 4)
        compare(list.contentY, list.originY + 4 * h)
        list.destroy()
    }

    function test_homeAndEnd() {
        const { list, h } = paged(4.5)
        list.goEnd()
        compare(list.currentIndex, 19)
        tryCompare(list, "atYEnd", true)
        list.pageDown()
        compare(list.currentIndex, 19, "no further than the last")
        list.goHome()
        compare(list.currentIndex, 0)
        compare(list.contentY, list.originY)
        list.pageUp()
        compare(list.currentIndex, 0, "no further than the first")
        list.destroy()
    }
}
