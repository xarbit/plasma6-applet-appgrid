/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The category sections: a category picked in the bar moves its cursor (so
    Down from the search field lands on that category), but Enter launches
    only from a cursor that is shown - the grid holding focus, as in the All
    grid (review 2026-12-13, F1-02).
*/

import QtQuick
import QtTest
import "../../package/contents/ui/controllers"

TestCase {
    id: testCase
    name: "CategoryGridView"
    when: windowShown
    width: 400
    height: 400

    GridHost { id: host; appsModel: appsStub }
    // With the cells' look, for their width.
    GridHost { id: styledHost; appsModel: appsStub; cellStyle: CellStyle {} }
    // The category's menu path: where an app of its own is shown.
    QtObject {
        id: appsStub
        function categoryMenuPath(name) { return name === "Games" ? "Games" : "" }
    }
    // The search field, which keeps focus after a pick in the bar.
    TextInput { id: field }

    QtObject {
        id: rows
        function rowForCategory(name) { return name === "Games" ? 0 : -1 }
        function categoryAt(row) { return "Games" }
        function flatIndexOfCategory(name) { return name === "Games" ? 0 : -1 }
        property int itemCount: 3
        property bool active: false
        property int columns: 0
        signal sectionsChanged()
        function proxyIndexAt(i) { return 40 + i }
        function storageIdAt(i) { return "app" + i + ".desktop" }
        function appAt(i) { return ({ storageId: "app" + i + ".desktop", name: "App " + i, proxyIndex: 40 + i, desktopFile: "/apps/app" + i + ".desktop" }) }
        // app2 in a sub-section.
        function folderAt(i) { return i === 2 ? "Games/Arcade/" : "" }
        function rowForFlatIndex(i) { return 1 }
    }

    // A favourites manager that records the toggles.
    QtObject {
        id: favorites
        property var toggled: []
        function isFavorite(sid) { return false }
        function toggleAll(sids) { toggled = toggled.concat(sids); return sids }
    }

    SignalSpy { id: launched; target: host; signalName: "launchAppRequested" }

    function test_aBarPickLaunchesNothingUntilTheGridHasFocus() {
        const c = Qt.createComponent("../../package/contents/ui/views/CategoryGridView.qml")
        verify(c.status === Component.Ready, c.errorString())
        const v = createTemporaryObject(c, testCase, { host: host, rowsModel: rows, model: 0, width: 400, height: 400 })
        verify(v)
        launched.clear()
        field.forceActiveFocus()
        v.scrollToCategory("Games")
        compare(v.appIndex, 0, "the cursor is on the category, for Down")
        v.activateCurrent()
        compare(launched.count, 0, "an unseen cursor launches nothing")
        v.forceActiveFocus()
        v.activateCurrent()
        compare(launched.count, 1)
        compare(launched.signalArguments[0][0], 40)
    }

    // The rows carry a category's key; its header shows the name.
    ListModel {
        id: keyedRows
        ListElement { isHeader: true; isSubheader: false; category: "Games"; title: ""; folder: ""; section: 0; firstIndex: 0; cells: 0 }
        ListElement { isHeader: false; isSubheader: true; category: "Games"; title: "Arcade"; folder: "Games/Arcade/"; section: 0; firstIndex: 0; cells: 0 }
    }
    GridHost {
        id: namingHost
        appsModel: ({ categoryName: key => key === "Games" ? "Spiele" : key })
    }

    function test_aHeaderShowsTheCategorysName() {
        const c = Qt.createComponent("../../package/contents/ui/views/CategoryGridView.qml")
        const v = createTemporaryObject(c, testCase, { host: namingHost, rowsModel: rows, model: keyedRows, width: 400, height: 400 })
        verify(v)
        tryVerify(() => {
            const queue = [v.contentItem]
            while (queue.length > 0) {
                const it = queue.shift()
                if (it.text === "Spiele")
                    return true
                for (let i = 0; i < it.children.length; ++i)
                    queue.push(it.children[i])
            }
            return false
        }, 2000, "a header named Spiele")
        // A subfolder's sub-header shows its name.
        tryVerify(() => {
            const queue = [v.contentItem]
            while (queue.length > 0) {
                const it = queue.shift()
                if (it.text === "Arcade")
                    return true
                for (let i = 0; i < it.children.length; ++i)
                    queue.push(it.children[i])
            }
            return false
        }, 2000, "a sub-header named Arcade")
    }

    // A list with a name for a screen reader (review 2026-12-13, Z10-DS).
    function test_theViewIsANamedList() {
        const c = Qt.createComponent("../../package/contents/ui/views/CategoryGridView.qml")
        const v = createTemporaryObject(c, testCase, { host: host, rowsModel: rows, model: 0 })
        compare(v.Accessible.role, Accessible.List)
        verify(v.Accessible.name.length > 0)
    }

    // Review 2026-12-14 (second round), F11-GLM: Space on a highlighted
    // recent toggles it into the selection, as in the app grid - it typed a
    // space into the search field.
    function test_spaceOnARecentTypesNothing() {
        const c = Qt.createComponent("../../package/contents/ui/views/CategoryGridView.qml")
        host.searchField = field
        field.text = ""
        const v = createTemporaryObject(c, testCase, { host: host, rowsModel: rows, model: 0, width: 400, height: 400 })
        v.forceActiveFocus()
        v.recentIndex = 0
        v.appIndex = -1
        keyClick(Qt.Key_Space)
        compare(field.text, "", "no space typed into the search")
        host.searchField = null
    }

    // The recents row is told the selection's anchor, as in the app grid:
    // a recent that is the anchor draws its ring there too (review
    // 2026-12-22, Z6).
    function test_theRecentsRowKnowsTheAnchor() {
        const c = Qt.createComponent("../../package/contents/ui/views/CategoryGridView.qml")
        const v = createTemporaryObject(c, testCase, { host: host, rowsModel: rows, model: 0, width: 400, height: 400, showRecents: true })
        verify(v.headerItem)
        v.selection.toggleAt(1)
        compare(v.selection.anchorSid, "app1.desktop")
        compare(v.headerItem.anchorSid, "app1.desktop")
        v.selection.clear()
        compare(v.headerItem.anchorSid, "")
    }

    // A wider view takes more columns, not wider cells, as the flat grid
    // (review 2026-12-22, Z9).
    function test_aWiderViewHasMoreColumns() {
        const c = Qt.createComponent("../../package/contents/ui/views/CategoryGridView.qml")
        const v = createTemporaryObject(c, testCase, { host: styledHost, rowsModel: rows, model: 0, width: 400, height: 400 })
        const narrow = v.columns
        const cell = v.cellWidth
        v.width = 1200
        verify(v.columns > narrow, narrow + " -> " + v.columns)
        verify(v.cellWidth < cell * 2, "cells about as wide: " + cell + " -> " + v.cellWidth)
    }

    // The menu key and Shift+F10 open the highlighted app's context menu,
    // as a right click does - the app grid had it, the sections not
    // (review 2026-12-15, F12-SO).
    SignalSpy { id: menuSpy; target: host; signalName: "appMenuRequested" }
    function test_theMenuKeyOpensTheAppsMenu() {
        const c = Qt.createComponent("../../package/contents/ui/views/CategoryGridView.qml")
        const v = createTemporaryObject(c, testCase, { host: host, rowsModel: rows, model: 0, width: 400, height: 400 })
        menuSpy.clear()
        v.forceActiveFocus()
        v.recentIndex = -1
        v.appIndex = 2
        keyClick(Qt.Key_Menu)
        compare(menuSpy.count, 1)
        compare(menuSpy.signalArguments[0][0], "app2.desktop")
        compare(menuSpy.signalArguments[0][1], "/apps/app2.desktop")
        compare(menuSpy.signalArguments[0][4], "Games/Arcade/", "shown under its sub-section")
        v.appIndex = 1
        keyClick(Qt.Key_F10, Qt.ShiftModifier)
        compare(menuSpy.count, 2)
        compare(menuSpy.signalArguments[1][4], "Games/", "under its category, as the menu names it")
    }

    // Review 2026-12-14 (second round), F15-GLM: Ctrl+D toggles the
    // highlighted app's favourite here too.
    function test_ctrlDTogglesTheFavourite() {
        const c = Qt.createComponent("../../package/contents/ui/views/CategoryGridView.qml")
        host.favoritesManager = favorites
        favorites.toggled = []
        const v = createTemporaryObject(c, testCase, { host: host, rowsModel: rows, model: 0, width: 400, height: 400 })
        v.forceActiveFocus()
        v.appIndex = 1
        keyClick(Qt.Key_D, Qt.ControlModifier)
        compare(favorites.toggled, ["app1.desktop"])
        host.favoritesManager = null
    }
}
