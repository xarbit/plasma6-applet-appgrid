/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The single-app context menu lists its entries in the order the file
    declares, with or without a jump list and the conditional entries
    (Add to Selection and its separator, Manage in Discover).
*/
import QtQuick
import QtTest
import "../../package/contents/ui/widgets"

TestCase {
    id: testCase
    name: "AppContextMenuOrder"
    when: windowShown

    Component {
        id: menuComp
        AppContextMenu {
            appActions: function(sid) { return sid === "withjump" ? [{ name: "new", text: "New Window", icon: "" }] : [] }
            launchAppAction: function() {}
            canManageInDiscover: function(sid) { return true }
            openInDiscover: function() {}
            pinToTaskManager: function() {}
            addToDesktop: function() {}
            editApplication: function() {}
            runRunnerAction: function() {}
        }
    }

    function labels(menu) {
        const out = []
        for (let i = 0; i < menu.count; ++i) {
            const it = menu.itemAt(i)
            out.push(it.text !== undefined && it.text !== "" ? it.text : "---")
        }
        return out.join(" | ")
    }

    // The single-app menu: the one holding Hide Application.
    function singleMenu(m) {
        for (let i = 0; i < m.data.length; ++i) {
            if (m.data[i].itemAt !== undefined && labels(m.data[i]).indexOf("Hide Application") >= 0)
                return m.data[i]
        }
        return null
    }

    readonly property string appGroup: "Add to Favorites | Add to Selection | --- | Pin to Task Manager"
        + " | Add to Desktop | Edit Application | Manage in Discover… | --- | Hide Application"

    function test_order() {
        const m = createTemporaryObject(menuComp, testCase.parent)
        const cases = [["plain", appGroup], ["withjump", "New Window | " + appGroup], ["plain", appGroup]]
        for (const [sid, expected] of cases) {
            m.showForApp(sid, "/x/" + sid + ".desktop", [], true)
            tryCompare(m, "popupStorageId", sid)
            tryVerify(() => labels(singleMenu(m)) === expected, 1000,
                      sid + ": " + labels(singleMenu(m)))
            m.close()
            wait(300) // past the reopen guard (a second click on the same tile closes)
        }
    }

    // A favourite with no .desktop file: no pin or desktop row that would do
    // nothing (port of main 142b74a).
    function test_noFileNoPinOrDesktop() {
        const m = createTemporaryObject(menuComp, testCase.parent)
        m.showForApp("kcm_mouse", "", [], true)
        tryCompare(m, "popupStorageId", "kcm_mouse")
        const menu = singleMenu(m)
        const shown = []
        for (let i = 0; i < menu.count; ++i)
            if (menu.itemAt(i).visible)
                shown.push(menu.itemAt(i).text)
        verify(shown.indexOf("Pin to Task Manager") < 0 && shown.indexOf("Add to Desktop") < 0, shown.join(" | "))
    }

    // The favourite row does what it said when shown: favourited meanwhile
    // elsewhere, "Add to Favorites" never removes it (port of main c1f39df).
    QtObject {
        id: favStub
        property var stored: []
        property var calls: []
        function isFavorite(id) { return stored.indexOf(id) >= 0 }
        function addFavorite(id) { calls = calls.concat(["add " + id]); stored = stored.concat([id]) }
        function removeFavorite(id) { calls = calls.concat(["remove " + id]); stored = stored.filter(s => s !== id) }
    }
    function test_theFavoriteRowDoesWhatItSaid() {
        const m = createTemporaryObject(menuComp, testCase.parent, { sharedFavoritesModel: favStub })
        favStub.stored = []
        favStub.calls = []
        m.showForApp("a", "/x/a.desktop", [], true)
        tryCompare(m, "popupStorageId", "a")
        verify(!m.popupIsFavorite)
        favStub.stored = ["applications:a"] // another launcher favourited it
        const menu = singleMenu(m)
        let row = null
        for (let i = 0; i < menu.count; ++i)
            if (menu.itemAt(i).text === "Add to Favorites")
                row = menu.itemAt(i)
        verify(row, "the Add row")
        row.clicked()
        compare(favStub.calls.length, 0, "nothing removed")
        verify(favStub.isFavorite("applications:a"))
    }
}
