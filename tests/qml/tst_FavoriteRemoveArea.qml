/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Coverage for FavoriteRemoveArea.qml's decisions: which dragged items a
    drop would remove (only the launcher's own drags, only favourites, and
    nothing while the drag is blocked over the Favorites tab), and a dragged
    folder.
*/

import QtQuick
import QtTest

import "../../package/contents/ui/controllers"

TestCase {
    name: "FavoriteRemoveArea"

    QtObject {
        id: favoritesStub
        property var favoritesGroupedModel: null
        function isFavorite(sid) { return sid === "kate.desktop" || sid === "gimp.desktop" }
    }
    // The real one: what a drag carries is its rule (draggedStorageIds).
    DragSource {
        id: sourceStub
    }
    // A drag from the launcher, and one from elsewhere.
    readonly property var own: ({ source: sourceStub })
    readonly property var foreign: ({ source: null })

    function make() {
        var c = Qt.createComponent("../../package/contents/ui/widgets/FavoriteRemoveArea.qml")
        verify(c.status === Component.Ready, "load error: " + c.errorString())
        return createTemporaryObject(c, null, { dragSource: sourceStub, favoritesManager: favoritesStub })
    }

    function init() {
        sourceStub.blockedOnFavoritesTab = false
        sourceStub.sourceStorageIds = []
        sourceStub.sourceStorageId = ""
        sourceStub.sourceFolderId = ""
    }

    function test_onlyFavoritesAreRemovable() {
        var area = make()
        sourceStub.sourceStorageIds = ["kate.desktop", "dolphin.desktop", "gimp.desktop"]
        compare(area._favoriteSids(own).join(","), "kate.desktop,gimp.desktop")
        verify(area._removable(own))
    }

    function test_singleDragUsesTheSourceId() {
        var area = make()
        sourceStub.sourceStorageId = "kate.desktop"
        compare(area._favoriteSids(own).join(","), "kate.desktop")
        sourceStub.sourceStorageId = "dolphin.desktop"
        verify(!area._removable(own))
    }

    function test_foreignOrBlockedDragsRemoveNothing() {
        var area = make()
        sourceStub.sourceStorageId = "kate.desktop"
        sourceStub.sourceFolderId = "f1"
        verify(!area._removable(foreign))
        sourceStub.blockedOnFavoritesTab = true
        verify(!area._removable(own))
    }

    function test_folderDrag() {
        var area = make()
        sourceStub.sourceFolderId = "f1"
        compare(area._folderId(own), "f1")
        verify(area._removable(own))
    }
}
