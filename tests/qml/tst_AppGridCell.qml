/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    AppGridView's folder cell builds a folder and nothing else - every
    folder row kept a hidden app cell (review 2026-12-14, F29-GLM) - and
    answers what the grid asks of any cell: its drop zone, its menu, a
    click.
*/

import QtQuick
import QtTest

import "../../package/contents/ui/controllers"
import "../../package/contents/ui/widgets"

TestCase {
    id: testCase
    name: "AppGridCell"
    when: windowShown

    CellStyle { id: look }

    QtObject {
        id: gridStub
        property real cellWidth: 120
        property real cellHeight: 120
        property bool _groupedGrid: true
        property real foldZoneInset: 0.1
        property var cellStyle: look
        property bool hideLabelsOnFavorites: false
        property bool favoritesActive: true
        property var dragSource: null
        property int currentIndex: -1
        property var opened: []
        property var menus: []
        function openFolderRequested(id) { opened = opened.concat([id]) }
        function folderContextMenuRequested(id) { menus = menus.concat([id]) }
    }

    Component {
        id: folderComponent
        AppGridFolderCell {
            grid: gridStub
            model: ({ index: 3, folderId: "f1", display: "Games", memberIcons: [] })
        }
    }

    function hasAppCell(item) {
        for (let i = 0; i < item.children.length; ++i) {
            const c = item.children[i]
            if (c.hasOwnProperty("newBadgeAllowed") || hasAppCell(c))
                return true
        }
        return false
    }

    function test_aFolderRowIsOnlyAFolder() {
        const cell = createTemporaryObject(folderComponent, testCase)
        verify(cell)
        verify(!hasAppCell(cell), "a folder cell holds no app cell")
        verify(cell.foldRect.width > 0, "the drop zone is the folder tile's")
        verify(cell.foldRect.width < cell.iconRect.width, "inset")
        compare(cell._sid, "", "a folder has no app id")

        cell.openContextMenu()
        compare(gridStub.menus, ["f1"])
        cell.bounceFeedback() // a folder has nothing to bounce, and does not throw
    }

    // A member that names no icon (a .desktop without Icon=) shows the
    // fallback in the preview, as its own cell does; past the members, none.
    function test_aMemberWithoutAnIconShowsTheFallback() {
        // Under the window: under the invisible test case nothing is visible.
        const cell = createTemporaryObject(folderComponent, testCase.parent, {
            model: ({ index: 3, folderId: "f1", display: "Games", memberIcons: ["", "kate"] })
        })
        verify(cell)
        const first = findChild(cell, "previewIcon0")
        const second = findChild(cell, "previewIcon1")
        const third = findChild(cell, "previewIcon2")
        verify(first && second && third)
        verify(first.visible, "a member without an icon still shows")
        verify(String(first.source).length > 0, "with the fallback")
        compare(String(second.source), "kate")
        verify(!third.visible, "no member there")
    }
}
