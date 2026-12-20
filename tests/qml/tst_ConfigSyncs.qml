/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    ModelConfigSync pushes the sort, on open, and nothing else:
    the search toggles, update checks and activities the controller follows
    itself (AppGridController::setConfig, review 2026-12-14, D2-DS), so each
    key has one owner (review 2026-12-13, E5-DS, E8-DS).
*/

import QtQuick
import QtTest

TestCase {
    id: testCase
    name: "ConfigSyncs"

    QtObject {
        id: model
        property int sortMode: -1
        property bool sortFavoritesAlphabetically: false
    }
    QtObject {
        id: cfg
        property int sortMode: 1
        property bool sortFavoritesAlphabetically: true
        property bool searchShowsHidden: true
    }

    function test_modelSyncPushesTheSortOnly() {
        const c = Qt.createComponent("../../package/contents/ui/controllers/ModelConfigSync.qml")
        verify(c.status === Component.Ready, c.errorString())
        // No searchShowsHidden here: writing it would throw - the search
        // toggle is the controller's.
        // The sort as there is one (Features.sortMode), live too.
        const s = createTemporaryObject(c, testCase, { appsModel: model, cfg: cfg, sortMode: 1 })
        s.sync()
        compare(model.sortMode, 1)
        s.sortMode = 0
        compare(model.sortMode, 0, "the usage history gone: alphabetical at once")
        compare(model.sortFavoritesAlphabetically, true)
    }
}
