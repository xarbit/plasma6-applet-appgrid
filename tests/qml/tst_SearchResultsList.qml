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

    function row(name) {
        return { name: name, subtext: "", iconName: "", resultType: "app",
                 sourceIndex: 0, category: "", installSource: "" }
    }

    function make() {
        var c = Qt.createComponent("../../package/contents/ui/views/SearchResultsList.qml")
        verify(c.status === Component.Ready, "SearchResultsList load error: " + c.errorString())
        var cs = Qt.createComponent("../../package/contents/ui/controllers/CellStyle.qml")
        verify(cs.status === Component.Ready, "CellStyle load error: " + cs.errorString())
        var style = cs.createObject(testCase)
        var obj = c.createObject(testCase, { width: 400, height: 600, searchField: field,
                                             model: results, cellStyle: style })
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
        results.clear()
        field.text = ""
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

        list.currentIndex = 2
        results.append(row("firefox bookmark"))   // a runner result arrives
        settle(list)
        compare(list.currentIndex, 2, "the chosen row stays chosen")
        list.destroy()
    }

    function test_newQuerySnapsToTop() {
        var list = make()
        field.text = "fire"
        results.append(row("Firefox"))
        settle(list)
        results.append(row("Firewall"))
        settle(list)
        list.currentIndex = 1

        field.text = "firew"
        results.clear()
        settle(list)
        results.append(row("Firewall"))
        settle(list)
        compare(list.currentIndex, 0, "a changed query snaps to the best match")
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
        list.currentIndex = 2
        results.remove(2)
        settle(list)
        verify(list.currentIndex >= 0 && list.currentIndex < list.count,
               "the selection stays inside the list")
        list.destroy()
    }
}
