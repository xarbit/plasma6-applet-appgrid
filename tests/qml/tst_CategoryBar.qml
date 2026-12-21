/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Coverage for CategoryBar.qml's tab routing: tabs are named by id, so a
    category whose name reads like an anchor tab ("All", "Favorites") is still
    its own category, for clicks, Alt+arrow stepping and mnemonics alike.
*/

import QtQuick
import QtTest

import "../../package/contents/ui/controllers"
import "../../package/contents/ui/js/categoryscroll.js" as CategoryScroll

import "../../package/contents/ui/widgets"

TestCase {
    id: testCase
    name: "CategoryBar"
    width: 800
    height: 100
    when: windowShown

    QtObject {
        id: appsStub
        signal categoriesChanged()
        signal hiddenAppsChanged()
        function categories() { return ["All", "Favorites", "Games"] }
        function nonEmptyCategories() { return categories() }
        function categoryIcon(name) { return "" }
        function categoryMenuPath(name) { return "" }
        function categoryName(key) { return key }
    }

    Component {
        id: barComponent
        CategoryBar {
            width: 800
            appsModel: appsStub
            hideEmptyCategories: false
        }
    }

    SignalSpy { id: categorySpy; signalName: "categorySelected" }
    SignalSpy { id: favoritesSpy; signalName: "favoritesToggled" }
    SignalSpy { id: stripSpy; signalName: "contextMenuRequested" }

    function make() {
        var bar = createTemporaryObject(barComponent, testCase)
        verify(bar)
        bar.refreshCategories()
        categorySpy.target = bar
        favoritesSpy.target = bar
        categorySpy.clear()
        favoritesSpy.clear()
        return bar
    }

    // A tab's context-menu request reaches the bar through the strip's own
    // signal (the strip used to reach into the bar's menu id instead).
    // The favourites switched off (General - Features): no Favorites tab,
    // and none to step to or reach by its Alt letter.
    function test_noFavoritesTabWhenSwitchedOff() {
        var bar = make()
        verify(bar.orderedTabs.indexOf(bar.favoritesTab) >= 0)
        bar.favoritesShown = false
        compare(bar.orderedTabs.indexOf(bar.favoritesTab), -1)
        // Not hidden: not made (the principle, owner 2026-12-20).
        compare(findChild(bar, "favoritesTabLeft").item, null)
        compare(findChild(bar, "favoritesTabRight").item, null)
        bar.favoritesFirst = true
        compare(bar.orderedTabs.indexOf(bar.favoritesTab), -1)
        compare(findChild(bar, "favoritesTabLeft").item, null)
        bar.favoritesShown = true
        verify(findChild(bar, "favoritesTabLeft").item !== null, "made when shown")
        compare(findChild(bar, "favoritesTabRight").item, null)
    }

    // No All tab (switched off, or the category sections): no button made.
    function test_noAllButtonWithoutTheTab() {
        var bar = make()
        verify(findChild(bar, "allTab").item !== null)
        bar.showAllTab = false
        compare(findChild(bar, "allTab").item, null)
        compare(bar.orderedTabs.indexOf(bar.allTab), -1)
    }

    function test_tabContextMenuGoesThroughTheStrip() {
        var bar = make()
        var strip = findChild(bar, "categoryTabStrip")
        verify(strip)
        stripSpy.target = strip
        stripSpy.clear()
        var button = null
        var queue = [strip]
        while (queue.length > 0 && !button) {
            let it = queue.shift()
            if (it !== strip && it.hasOwnProperty("bar") && typeof it.contextMenuRequested === "function")
                button = it
            for (let i = 0; i < it.children.length; ++i)
                queue.push(it.children[i])
        }
        verify(button, "no category tab button")
        button.contextMenuRequested("Games")
        compare(stripSpy.count, 1)
        compare(stripSpy.signalArguments[0][0], "Games")
    }

    // An app or a category tile dropped on a tab: asked first (the tab
    // shows it takes it), then handed on with what the drag carries; the
    // tab does not open on the hover. Without the bar's callbacks, no drop.
    property var dropCalls: []
    Item {
        id: dragItem
        width: 10; height: 10
        Drag.dragType: Drag.Internal
        Drag.hotSpot: Qt.point(5, 5)
    }
    DragSource { id: dragSource }
    function tabOf(bar, key) {
        const queue = [bar]
        while (queue.length > 0) {
            const it = queue.shift()
            if (it.modelData === key && it.hasOwnProperty("bar"))
                return it
            for (let i = 0; i < it.children.length; ++i)
                queue.push(it.children[i])
        }
        return null
    }
    // A drag carries the menu path its app was shown under (a section's),
    // and lets go of it at its end.
    function test_aDragCarriesItsScope() {
        dragSource._activate(dragSource._identityOf({ storageId: "a.desktop", folderId: "", menuScope: "Games/" }, []), {}, "")
        compare(dragSource.sourceMenuScope, "Games/")
        dragSource.endDrag()
        compare(dragSource.sourceMenuScope, undefined)
    }

    function test_aDropOnATab() {
        // In the window's scene: a drag reaches only what is shown.
        var bar = createTemporaryObject(barComponent, testCase.parent)
        bar.refreshCategories()
        categorySpy.target = bar
        categorySpy.clear()
        dragItem.parent = testCase.parent
        dropCalls = []
        // Games moves, with Ctrl adds; Favorites (a category of that name)
        // adds, as for an app in several.
        bar.categoryDropAction = (key, sids, folderId, scope, copy) =>
            sids.length === 0 ? "" : key === "Games" ? (copy ? "add" : "move") : key === "Favorites" ? "add" : ""
        bar.dropOnCategory = (key, sids, folderId, scope, copy) => {
            dropCalls.push(key + " " + sids.join(",") + " [" + folderId + "] " + scope + (copy ? " copy" : ""))
            return true
        }
        const tab = tabOf(bar, "Games")
        verify(tab)
        dragSource.sourceStorageIds = ["a.desktop", "b.desktop"]
        dragSource.sourceMenuScope = "Office/"
        dragItem.Drag.source = dragSource
        const at = tab.mapToItem(dragItem.parent, tab.width / 2, tab.height / 2)
        dragItem.x = at.x - 5
        dragItem.y = at.y - 5
        dragItem.Drag.active = true
        tryVerify(() => tab.dropTarget, 1000, "the tab shows it takes the drop")
        // Marked as the drop's, not as selected (U5).
        verify(!tab.checked, "not the selected look")
        verify(findChild(tab, "tabDropMark").visible)
        verify(!findChild(tab, "tabDropAdds").visible, "moved: no +")
        compare(categorySpy.count, 0, "and does not open")
        // Passed on without a drop: no longer lit.
        dragItem.x = at.x - 5 + tab.width * 3
        tryVerify(() => !tab.dropTarget, 1000, "left: not lit")
        dragItem.x = at.x - 5
        tryVerify(() => tab.dropTarget, 1000)
        compare(dragItem.Drag.drop(), Qt.MoveAction)
        dragItem.Drag.active = false
        compare(dropCalls, ["Games a.desktop,b.desktop [] Office/"], "with the scope the drag carries")
        verify(!tab.dropTarget)
        // One it refuses: not taken, nothing handed on.
        const all = tabOf(bar, "All")
        const there = all.mapToItem(dragItem.parent, all.width / 2, all.height / 2)
        dragItem.x = there.x - 5
        dragItem.y = there.y - 5
        dragItem.Drag.active = true
        verify(!all.dropTarget)
        compare(dragItem.Drag.drop(), Qt.IgnoreAction)
        dragItem.Drag.active = false
        compare(dropCalls.length, 1)
        // Ctrl (Plasma's copy action): added, the drop says copy.
        dragItem.Drag.proposedAction = Qt.CopyAction
        dragItem.x = at.x - 5
        dragItem.y = at.y - 5
        dragItem.Drag.active = true
        tryVerify(() => tab.dropTarget)
        compare(findChild(tab, "tabDropArea").offered, Qt.CopyAction, "the pointer shows the copy mark")
        verify(findChild(tab, "tabDropAdds").visible, "added: the +")
        compare(dragItem.Drag.drop(), Qt.CopyAction)
        dragItem.Drag.active = false
        compare(dropCalls[1], "Games a.desktop,b.desktop [] Office/ copy")
        // A tab that adds without Ctrl: the drop says copy too.
        dragItem.Drag.proposedAction = Qt.MoveAction
        const help = tabOf(bar, "Favorites")
        const atHelp = help.mapToItem(dragItem.parent, help.width / 2, help.height / 2)
        dragItem.x = atHelp.x - 5
        dragItem.y = atHelp.y - 5
        dragItem.Drag.active = true
        tryVerify(() => help.dropTarget)
        compare(dragItem.Drag.drop(), Qt.CopyAction, "added: KDE's copy mark")
        dragItem.Drag.active = false
        dragSource.sourceStorageIds = []
        dragSource.sourceMenuScope = undefined
        dragItem.parent = testCase
    }

    // A tab dragged along the bar with the mouse, while tabs move: let go
    // past the next one, it goes before the one after (or last); the strip
    // does not scroll, the tab does not open. Not movable: no move.
    SignalSpy { id: movedSpy; signalName: "categoryMoved" }
    function test_aTabIsDraggedAlong() {
        // Narrow: the tabs overflow, so the strip's Flickable would scroll.
        var bar = createTemporaryObject(barComponent, testCase.parent, { tabsMovable: true, width: 400, appsModel: manyStub })
        bar.refreshCategories()
        categorySpy.target = bar
        categorySpy.clear()
        const flick = findChild(bar, "categoryFlick")
        tryVerify(() => flick.contentX === 0 && flick.contentWidth > flick.width, 1000, "overflowing")
        movedSpy.target = bar
        movedSpy.clear()
        // Scrolled in a little: a drag to the right could scroll it back.
        flick._suppressContentXAnim = true
        flick.contentX = tabOf(bar, "Cat1").x
        flick._suppressContentXAnim = false
        const startX = flick.contentX
        verify(startX > 0)
        const first = tabOf(bar, "Cat1")
        const last = tabOf(bar, "Cat3")
        // In the bar's coordinates: the tab moves under the pointer.
        const from = first.mapToItem(bar, first.width / 2, first.height / 2)
        const to = last.mapToItem(bar, last.width - 2, last.height / 2)
        const dragTo = () => {
            mousePress(bar, from.x, from.y)
            for (let i = 1; i <= 10; i++)
                mouseMove(bar, from.x + (to.x - from.x) * i / 10, from.y)
        }
        const dragAlong = () => {
            dragTo()
            mouseRelease(bar, to.x, from.y)
        }
        dragTo()
        // Before it is let go it follows the pointer, and the others make
        // room: Cat2 and Cat3 aside to the left, by its width; Cat4 stays.
        compare(first.mapToItem(bar, first.width / 2, 0).x, to.x, "under the pointer")
        verify(!flick.dragging, "the strip did not take the drag")
        const room = first.width + first.parent.spacing
        tryCompare(tabOf(bar, "Cat2"), "shift", -room)
        compare(tabOf(bar, "Cat3").shift, -room)
        compare(tabOf(bar, "Cat4").shift, 0)
        mouseRelease(bar, to.x, from.y)
        compare(movedSpy.count, 1)
        compare(movedSpy.signalArguments[0][0], "Cat1")
        compare(movedSpy.signalArguments[0][1], "Cat4", "let go past Cat3's middle: before Cat4")
        compare(categorySpy.count, 0, "nor the tab open")
        // Let go: no tab left pressed (lit as selected), nothing aside.
        verify(!first.pressed && !first.down, "the dragged tab is not left pressed")
        compare(tabOf(bar, "Cat2").shift, 0)
        // Not movable: a click-and-drag moves nothing.
        bar.tabsMovable = false
        dragAlong()
        compare(movedSpy.count, 1)
    }

    // Dragged towards an edge and held there, the strip scrolls on that way
    // and carries the tab along under the pointer; let go, it lands among
    // the tabs scrolled in. Picked up near an edge, nothing scrolls.
    function test_aTabDraggedToTheEdgeScrollsTheStrip() {
        var bar = createTemporaryObject(barComponent, testCase.parent, { tabsMovable: true, width: 400, appsModel: manyStub })
        bar.refreshCategories()
        movedSpy.target = bar
        movedSpy.clear()
        const flick = findChild(bar, "categoryFlick")
        tryVerify(() => flick.contentX === 0 && flick.contentWidth > flick.width, 1000, "overflowing")
        const tab = tabOf(bar, "Cat0")
        const from = tab.mapToItem(bar, tab.width / 2, tab.height / 2)
        // Near the right end of the strip.
        const edgeX = flick.mapToItem(bar, flick.width - 4, 0).x
        mousePress(bar, from.x, from.y)
        for (let i = 1; i <= 10; i++)
            mouseMove(bar, from.x + (edgeX - from.x) * i / 10, from.y)
        tryVerify(() => flick.contentX > 60, 3000, "scrolled on")
        compare(tab.mapToItem(bar, tab.width / 2, 0).x, edgeX, "the tab still under the pointer")
        // Where the pointer is in the scrolled row: it lands there.
        const strip = findChild(bar, "categoryTabStrip")
        const rowX = flick.contentX + flick.width - 4
        const expected = CategoryScroll.tabDropBefore(strip._itemRects(), strip.shownCategories, rowX, "Cat0", false)
        verify(["Cat0", "Cat1", "Cat2", "Cat3", ""].indexOf(expected) < 0, "a tab scrolled in: " + expected)
        mouseRelease(bar, edgeX, from.y)
        compare(movedSpy.count, 1)
        compare(movedSpy.signalArguments[0][1], expected, "it lands where the pointer is in the scrolled row")
        // Picked up right at the left edge, held still: no scrolling back.
        // On the tab shown at the left edge, whatever the scrolling left
        // there: the gap between two tabs picks up nothing. Once the tabs
        // that made room have slid back (here no tree rebuilds them).
        tryVerify(() => strip.shownCategories.every(key => {
            const tab = tabOf(bar, key)
            return Math.abs(tab.mapToItem(bar, 0, 0).x - tab.parent.mapToItem(bar, tab.x, 0).x) < 0.5
        }), 1000, "slid back")
        const scrolled = flick.contentX
        const edgeTab = strip.shownCategories.map(k => tabOf(bar, k)).find(t => t.x + t.width > scrolled + 3)
        const left = edgeTab.mapToItem(bar, Math.max(0, scrolled - edgeTab.x) + 3, 0).x
        mousePress(bar, left, from.y)
        mouseMove(bar, left + Application.styleHints.startDragDistance + 2, from.y)
        verify(strip.movingKey !== "", "picked up")
        // A while, held still: nothing may scroll meanwhile (a check that
        // something does not happen has to watch for a time).
        wait(300)
        compare(flick.contentX, scrolled, "not towards the edge: no scroll")
        mouseRelease(bar, left + Application.styleHints.startDragDistance + 2, from.y)
    }

    // A finger on a movable tab still flicks the bar: the tabs move by the
    // mouse only.
    function test_aFingerFlicksOverMovableTabs() {
        var bar = createTemporaryObject(barComponent, testCase.parent, { tabsMovable: true, width: 400, appsModel: manyStub })
        bar.refreshCategories()
        movedSpy.target = bar
        movedSpy.clear()
        const flick = findChild(bar, "categoryFlick")
        tryVerify(() => flick.contentX === 0 && flick.contentWidth > flick.width, 1000, "overflowing")
        const tab = tabOf(bar, "Cat2")
        const at = tab.mapToItem(bar, tab.width / 2, tab.height / 2)
        const touch = touchEvent(bar)
        touch.press(0, bar, at.x, at.y).commit()
        for (let i = 1; i <= 10; i++)
            touch.move(0, bar, at.x - 15 * i, at.y).commit()
        touch.release(0, bar, at.x - 150, at.y).commit()
        tryVerify(() => flick.contentX > 0, 1000, "flicked")
        compare(movedSpy.count, 0, "and no tab moved")
    }

    // A finger on a movable tab: a tap selects it; a long press lifts it
    // and opens its menu only when let go without a drag - open at once,
    // the menu would take the touch; lifted and dragged, it moves.
    SignalSpy { id: tabMenuSpy; signalName: "categoryMenuRequested" }
    function test_aFingerLiftsAMovableTab() {
        var bar = createTemporaryObject(barComponent, testCase.parent, { tabsMovable: true, width: 400, appsModel: manyStub })
        bar.refreshCategories()
        categorySpy.target = bar
        categorySpy.clear()
        movedSpy.target = bar
        movedSpy.clear()
        tabMenuSpy.target = bar
        tabMenuSpy.clear()
        const tab = tabOf(bar, "Cat1")
        const mover = findChild(tab, "tabMover")
        const at = tab.mapToItem(bar, tab.width / 2, tab.height / 2)
        const hold = Application.styleHints.mousePressAndHoldInterval + 200
        // A tap.
        let touch = touchEvent(bar)
        touch.press(0, bar, at.x, at.y).commit()
        touch.release(0, bar, at.x, at.y).commit()
        compare(categorySpy.count, 1, "a tap selects")
        compare(categorySpy.signalArguments[0][0], "Cat1")
        // Held, let go still: lifted, then its menu - not at the hold.
        touch = touchEvent(bar)
        touch.press(0, bar, at.x, at.y).commit()
        tryVerify(() => mover.lifted, hold, "lifted")
        compare(tabMenuSpy.count, 0, "no menu while held")
        touch.release(0, bar, at.x, at.y).commit()
        compare(tabMenuSpy.count, 1, "the menu on the release")
        compare(tabMenuSpy.signalArguments[0][0], "Cat1")
        verify(!mover.lifted)
        // Held, then dragged: it moves, no menu - and the bar, scrolled in a
        // little so it could scroll back, does not.
        const flick = findChild(bar, "categoryFlick")
        flick._suppressContentXAnim = true
        flick.contentX = tab.x
        flick._suppressContentXAnim = false
        const startX = flick.contentX
        verify(startX > 0)
        at.x = tab.mapToItem(bar, tab.width / 2, 0).x
        const to = tabOf(bar, "Cat3").mapToItem(bar, tabOf(bar, "Cat3").width - 2, at.y)
        touch = touchEvent(bar)
        touch.press(0, bar, at.x, at.y).commit()
        tryVerify(() => mover.lifted, hold)
        for (let i = 1; i <= 10; i++)
            touch.move(0, bar, at.x + (to.x - at.x) * i / 10, at.y).commit()
        verify(mover.moving)
        verify(!flick.dragging, "the bar did not take the drag")
        touch.release(0, bar, to.x, at.y).commit()
        compare(movedSpy.count, 1)
        compare(movedSpy.signalArguments[0][0], "Cat1")
        compare(movedSpy.signalArguments[0][1], "Cat4")
        compare(tabMenuSpy.count, 1, "no menu after a drag")
        compare(categorySpy.count, 1, "nor selected")
    }

    // While the menu is arranged here the tabs follow its tree at once:
    // its order, a new name and icon - before the apps' model has them.
    QtObject {
        id: pathStub
        signal categoriesChanged()
        signal hiddenAppsChanged()
        function categories() { return ["Games", "Office", "Help"] }
        function nonEmptyCategories() { return categories() }
        function categoryIcon(name) { return "old-icon" }
        function categoryMenuPath(name) { return name + "/" }
        function categoryName(key) { return key }
    }
    function test_theTabsFollowTheTree() {
        var bar = createTemporaryObject(barComponent, testCase, { appsModel: pathStub })
        bar.refreshCategories()
        compare(bar.categoryList, ["Games", "Office", "Help"])
        bar.menuGroups = [{ path: "Help/", name: "Hilfe", icon: "help" }, { path: "Games/", name: "Spiele", icon: "joystick" },
                          { path: "Office/", name: "Office", icon: "" }]
        compare(bar.categoryList, ["Help", "Games", "Office"])
        compare(bar.tabLabel("Games"), "Spiele")
        compare(bar.tabIcon("Games"), "joystick")
        compare(bar.tabIcon("Office"), "old-icon", "no icon of its own: the model's")
        compare(tabOf(bar, "Help").label, "Hilfe", "the tab shows it")
        bar.menuGroups = null
        compare(bar.categoryList, ["Games", "Office", "Help"])
        compare(bar.tabLabel("Games"), "Games")
    }

    // A click selects a tab, movable or not - and while the tree follows
    // (menuGroups given anew at every change, as a click's own navigation
    // does).
    function test_aClickSelectsATab_data() {
        return [{ tag: "fixed", movable: false }, { tag: "movable", movable: true }]
    }
    function test_aClickSelectsATab(data) {
        var bar = createTemporaryObject(barComponent, testCase.parent, { tabsMovable: data.movable, appsModel: pathStub })
        bar.refreshCategories()
        const groups = () => [{ path: "Games/", name: "Games", icon: "" }, { path: "Office/", name: "Office", icon: "" },
                              { path: "Help/", name: "Help", icon: "" }]
        bar.menuGroups = groups()
        bar.categorySelected.connect(key => { bar.selectedCategory = key; bar.menuGroups = groups() })
        categorySpy.target = bar
        categorySpy.clear()
        const office = tabOf(bar, "Office")
        mousePress(office)
        verify(office.down, "shown pressed while held")
        mouseRelease(office)
        compare(categorySpy.count, 1)
        compare(categorySpy.signalArguments[0][0], "Office")
        compare(tabOf(bar, "Office"), office, "the same tabs kept, not rebuilt")
        tryVerify(() => tabOf(bar, "Office").checked)
        verify(!tabOf(bar, "Games").checked)
        mouseClick(tabOf(bar, "Help"))
        compare(categorySpy.count, 2)
        tryVerify(() => tabOf(bar, "Help").checked)
        verify(!tabOf(bar, "Office").checked)
    }

    // A finger has no right button: a long press on a category tab opens
    // its menu, as it opens a tile's (review 2026-12-15, F29-SO).
    function test_aLongPressOpensATabsMenu() {
        const win = Qt.createQmlObject("import QtQuick; Window { width: 800; height: 100; visible: true }", testCase)
        var bar = make()
        bar.parent = win.contentItem
        var strip = findChild(bar, "categoryTabStrip")
        stripSpy.target = strip
        stripSpy.clear()
        waitForRendering(bar)
        var button = null
        var queue = [strip]
        while (queue.length > 0 && !button) {
            let it = queue.shift()
            if (it !== strip && it.hasOwnProperty("bar") && typeof it.contextMenuRequested === "function" && it.visible && it.width > 0)
                button = it
            for (let i = 0; i < it.children.length; ++i)
                queue.push(it.children[i])
        }
        verify(button, "a category tab")
        const seq = touchEvent(button)
        seq.press(0, button, button.width / 2, button.height / 2).commit()
        wait(Qt.styleHints.mousePressAndHoldInterval + 200)
        seq.release(0, button, button.width / 2, button.height / 2).commit()
        compare(stripSpy.count, 1)
        bar.destroy()
        win.destroy()
    }

    // Review 2026-12-14 (second round), F21-DS: right to left, the strip
    // reads from the right - its first category rightmost - and starts at
    // that end when its tabs overflow.
    function test_rightToLeftReadsFromTheRight() {
        layoutDirection.setRightToLeft(true)
        try {
            const bar = createTemporaryObject(narrowBarComponent, testCase)
            verify(bar)
            bar.refreshCategories()
            const strip = findChild(bar, "categoryTabStrip")
            verify(strip)
            waitForRendering(bar)
            let first = null, last = null
            const queue = [strip]
            while (queue.length > 0) {
                let it = queue.shift()
                if (it.hasOwnProperty("modelData") && it.hasOwnProperty("bar")) {
                    if (it.modelData === "Cat0") first = it
                    if (it.modelData === "Cat11") last = it
                }
                for (let i = 0; i < it.children.length; ++i)
                    queue.push(it.children[i])
            }
            verify(first && last, "the tabs")
            verify(first.x > last.x, "the first category is rightmost: " + first.x + " <= " + last.x)
            tryVerify(() => {
                const p = first.mapToItem(strip, first.width, 0)
                return p.x <= strip.width + 1 && p.x > strip.width / 2
            }, 2000, "the strip starts at the reading start, its right end")
        } finally {
            layoutDirection.setRightToLeft(false)
        }
    }

    QtObject {
        id: manyStub
        signal categoriesChanged()
        signal hiddenAppsChanged()
        function categories() { const out = []; for (let i = 0; i < 12; ++i) out.push("Cat" + i); return out }
        function nonEmptyCategories() { return categories() }
        function categoryIcon(name) { return "" }
        function categoryMenuPath(name) { return "" }
        function categoryName(key) { return key }
    }
    Component {
        id: narrowBarComponent
        CategoryBar {
            width: 300
            appsModel: manyStub
            hideEmptyCategories: false
        }
    }

    function test_categoriesNamedLikeAnchorsAreCategories() {
        var bar = make()
        compare(bar.orderedTabs.length, 5, "All, three categories, Favorites")
        bar.selectTab("All")
        compare(categorySpy.count, 1)
        compare(categorySpy.signalArguments[0][0], "All", "the category, not the All tab")
        bar.selectTab("Favorites")
        compare(favoritesSpy.count, 0, "the category, not the Favorites tab")
        compare(categorySpy.signalArguments[1][0], "Favorites")

        bar.selectTab(bar.allTab)
        compare(categorySpy.signalArguments[2][0], "", "the All tab clears the category")
        bar.selectTab(bar.favoritesTab)
        compare(favoritesSpy.count, 1)
    }

    // A sideways swipe pages to the neighbouring tabs: there must be one
    // that way, wherever Favorites sits (QA 2026-12-15).
    function test_theNeighboursFollowWhereFavoritesSits() {
        var bar = make()
        for (const first of [false, true]) {
            bar.favoritesFirst = first
            const tabs = bar.orderedTabs
            compare(tabs[first ? 0 : tabs.length - 1], bar.favoritesTab)
            bar.favoritesActive = true
            compare(bar.currentTab, bar.favoritesTab)
            compare(first ? bar.previousTab : bar.nextTab, "", "Favorites at the " + (first ? "start" : "end"))
            compare(first ? bar.nextTab : bar.previousTab, tabs[first ? 1 : tabs.length - 2])
            bar.favoritesActive = false
            bar.selectedCategory = tabs[first ? tabs.length - 1 : 1]
            compare(first ? bar.nextTab : bar.previousTab, first ? "" : bar.allTab, "the other end")
        }
    }

    function test_steppingVisitsEveryTab() {
        var bar = make()
        bar.selectedCategory = ""
        compare(bar.currentTab, bar.allTab)
        bar.selectAdjacentCategory(1)
        compare(categorySpy.signalArguments[0][0], "All", "steps from the All tab to the category")
        bar.selectedCategory = "All"
        compare(bar.currentTab, "All")
        bar.selectAdjacentCategory(1)
        compare(categorySpy.signalArguments[1][0], "Favorites")
    }

    function test_mnemonicsUseLabelsAndRouteById() {
        var bar = make()
        // The All tab takes A from its label; the category "All" falls back to L.
        verify(bar.selectByMnemonic(Qt.Key_A))
        compare(categorySpy.signalArguments[0][0], "", "Alt+A is the All tab")
        verify(bar.selectByMnemonic(Qt.Key_L))
        compare(categorySpy.signalArguments[1][0], "All", "Alt+L is the category")
        compare(bar.mnemonicRichText("All"), "A<u>l</u>l")
        // The All tab shows only its icon: its tooltip names the letter
        // (review 2026-12-14, F27-GLM).
        compare(bar.anchorToolTip(bar.allTab), "All (Alt+A)")
    }

    // The tab strip scrolls a picked tab into view and back to the start.
    function test_stripScrollsWithoutErrors() {
        var bar = make()
        bar.selectedCategory = "Games"
        bar.scrollToSelected()
        wait(50)
        bar.selectedCategory = ""
        bar.scrollToSelected()
        wait(50)
        compare(bar.hoveredTab(), "", "nothing under the pointer")
    }

    // "Hide empty categories" applies as soon as it changes: nothing else
    // rebuilds the tabs on a settings change (the model's categoriesChanged
    // only fires when the category source changes, #200).
    QtObject {
        id: emptyAwareStub
        signal categoriesChanged()
        signal hiddenAppsChanged()
        function categories() { return ["Games", "Office"] }
        function nonEmptyCategories() { return ["Games"] }
        function categoryIcon(name) { return "" }
        function categoryMenuPath(name) { return "" }
        function categoryName(key) { return key }
    }

    // Without the All tab (the category sections): no All to step to, and
    // the top of the list - no category picked - marks the first category.
    function test_withoutAllTheFirstCategoryIsTheTop() {
        var bar = make()
        bar.appsModel = emptyAwareStub
        bar.showAllTab = false
        compare(bar.orderedTabs.indexOf(bar.allTab), -1)
        bar.selectedCategory = ""
        compare(bar.currentTab, "Games")
        bar.selectedCategory = "Office"
        compare(bar.currentTab, "Office")
        bar.showAllTab = true
        bar.selectedCategory = ""
        compare(bar.currentTab, bar.allTab)
    }

    function test_hideEmptyCategoriesAppliesAtOnce() {
        var bar = make()
        bar.appsModel = emptyAwareStub
        compare(bar.categoryList, ["Games", "Office"], "empty categories shown")
        bar.hideEmptyCategories = true
        compare(bar.categoryList, ["Games"], "and hidden right after the setting changes")
        bar.hideEmptyCategories = false
        compare(bar.categoryList, ["Games", "Office"])
    }

    // The arrows page the strip a viewport at a time, never past its ends,
    // and back again (review 2026-12-14 second round, F30-DS: the paging
    // rule had a test, the strip using it none).
    function test_pagingStaysWithinTheStrip() {
        const bar = createTemporaryObject(narrowBarComponent, testCase)
        bar.refreshCategories()
        const strip = findChild(bar, "categoryTabStrip")
        const flick = findChild(strip, "categoryFlick")
        verify(flick)
        waitForRendering(bar)
        verify(flick.contentWidth > flick.width, "more tabs than fit")
        const start = flick.contentX
        const end = flick.originX + flick.contentWidth - flick.width
        strip.pageRight()
        tryVerify(() => flick.contentX > start, 2000, "a page right")
        // The last page leaves room for the arrow (clampToReserve): it ends
        // where another page moves nothing, never past the content.
        let previous = -1
        for (let i = 0; i < 20 && Math.abs(flick.contentX - previous) >= 1; ++i) {
            previous = flick.contentX
            strip.pageRight()
            wait(400)
        }
        const last = flick.contentX
        verify(last <= end + 1, "never past the content")
        strip.pageRight()
        wait(400)
        compare(Math.round(flick.contentX), Math.round(last), "stops at the end")
        for (let i = 0; i < 20 && flick.contentX > start + 1; ++i) {
            strip.pageLeft()
            wait(400)
        }
        tryVerify(() => Math.abs(flick.contentX - start) < 1, 3000, "back at the start")
    }

    // A German menu: the tabs are its categories' keys, named by caption.
    QtObject {
        id: keyedStub
        signal categoriesChanged()
        signal hiddenAppsChanged()
        readonly property var names: ({ Games: "Spiele", Office: "Büro" })
        function categories() { return ["Games", "Office"] }
        function nonEmptyCategories() { return categories() }
        function categoryIcon(key) { return "" }
        function categoryMenuPath(key) { return key }
        function categoryName(key) { return names[key] || key }
    }

    // A tab is its category's key - what the bar selects, what a setting
    // stores - and shows the category's name, its Alt letter taken from the
    // name (Alt+S for "Spiele", not the key's G).
    function test_aTabIsItsKeyAndShowsItsName() {
        const bar = createTemporaryObject(barComponent, testCase, { appsModel: keyedStub })
        verify(bar)
        categorySpy.target = bar
        categorySpy.clear()
        compare(bar.categoryList, ["Games", "Office"])
        let tab = null
        const queue = [findChild(bar, "categoryTabStrip")]
        while (queue.length > 0 && !tab) {
            const it = queue.shift()
            if (it.hasOwnProperty("modelData") && it.hasOwnProperty("bar") && it.modelData === "Games")
                tab = it
            for (let i = 0; i < it.children.length; ++i)
                queue.push(it.children[i])
        }
        verify(tab, "the Games tab")
        compare(tab.label, "Spiele")
        compare(tab.Accessible.name, "Spiele")
        tab.clicked()
        compare(categorySpy.count, 1)
        compare(categorySpy.signalArguments[0][0], "Games")
        categorySpy.clear()
        verify(bar.selectByMnemonic(Qt.Key_S))
        compare(categorySpy.count, 1)
        compare(categorySpy.signalArguments[0][0], "Games")
    }
}
