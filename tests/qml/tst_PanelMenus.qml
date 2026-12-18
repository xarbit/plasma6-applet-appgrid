/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Coverage for PanelMenus.qml: it loads from plain stubs, a search
    result's menu asks the runner about the runner's own row, not the
    unified search row, and the category and menu folder menus edit the
    right path.
*/

import QtQuick
import QtTest

import "../../package/contents/ui/views"

TestCase {
    id: testCase
    name: "PanelMenus"
    width: 400
    height: 400
    when: windowShown

    property var favoriteIdRows: []
    property var actionRows: []
    property var editedPaths: []

    QtObject {
        id: cfgStub
        property bool favoriteFoldersEnabled: false
        property bool enableActivities: false
    }

    QtObject {
        id: searchStub
        function get(index) { return index === 7 ? ({ sourceIndex: 2 }) : null }
        function runnerActions(index) { testCase.actionRows.push(index); return [] }
    }

    Component {
        id: menusComponent
        PanelMenus {
            cfg: cfgStub
            searchModel: searchStub
            launcherActions: ({
                pinToTaskManager: df => {}, addToDesktop: df => {},
                canPinToTaskManager: () => false, canAddToDesktop: () => false,
                editMenuItem: path => testCase.editedPaths.push(path)
            })
            plasmoidBridge: ({
                menuTreeModel: null,
                launchService: ({ appActions: sid => [], launchAction: (sid, name) => {}, isFile: sid => false, openWithFor: sid => [] }),
                systemActions: ({ canManageInDiscover: sid => false, openInDiscover: sid => {} }),
                runner: ({
                    favoriteId: function(row) { testCase.favoriteIdRows.push(row); return "" },
                    runAction: (row, action) => false
                })
            })
        }
    }

    function test_runnerResultUsesTheRunnerRow() {
        favoriteIdRows = []
        actionRows = []
        var menus = createTemporaryObject(menusComponent, testCase)
        verify(menus)
        menus.showForRunnerResult(7)
        compare(favoriteIdRows.join(","), "2", "the runner's row")
        compare(actionRows.join(","), "7", "actions by the unified row")
        menus.showForRunnerResult(3)
        compare(favoriteIdRows.length, 1, "no menu for a row that isn't there")
        menus.close()
    }

    // A category tab's and a menu folder's menu: what they open for, and the
    // path the menu editor opens at.
    function test_categoryAndMenuFolderMenus() {
        editedPaths = []
        var menus = createTemporaryObject(menusComponent, testCase,
                                          { appsModel: { categoryMenuPath: key => "/" + key + "/",
                                                         categoryName: key => key === "Games" ? "Spiele" : key } })
        menus.showForCategory("Games")
        compare(menus._menuContext.kind, "category")
        compare(menus._menuContext.key, "Games")
        const menuMenu = findChild(menus, "menuMenu")
        verify(menuMenu)
        verify(menuMenu.entries[0].text.indexOf("Spiele") >= 0, "the menu names the category: " + menuMenu.entries[0].text)
        menus._runMenu("editCategory")
        menus._runMenu("editMenu")
        menus.showForMenuFolder("Office/")
        compare(menus._menuContext.kind, "menuFolder")
        compare(menus._menuContext.appIds.length, 0)
        menus._runMenu("editMenu")
        compare(editedPaths.join(","), "/Games/,,Office/")
        menus.close()
    }

    // Over the grid, the menus leave the cells their hover and their
    // clicks, and keep where a right click was (#209).
    Window {
        id: win
        width: 200
        height: 200
        visible: true
        MouseArea {
            id: cellStub
            anchors.fill: parent
            hoverEnabled: true
            acceptedButtons: Qt.LeftButton | Qt.RightButton
            property int clicks: 0
            onClicked: clicks++
        }
    }

    function test_cellsKeepHoverAndClicks() {
        var menus = createTemporaryObject(menusComponent, win.contentItem, { "anchors.fill": win.contentItem })
        tryVerify(() => win.visible)
        waitForRendering(win.contentItem)
        mouseMove(cellStub, 50, 50, -1, Qt.NoButton)
        mouseMove(cellStub, 60, 60, -1, Qt.NoButton)
        tryVerify(() => cellStub.containsMouse, 1000, "the cell still hovers")
        mouseClick(cellStub, 80, 90, Qt.RightButton)
        compare(cellStub.clicks, 1, "the cell still gets the click")
        compare(menus._pointer, Qt.point(80, 90), "where the menu opens")
    }
}
