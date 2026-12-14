/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    ModelConfigSync pushes sort and categories, on open, and nothing else:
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
        property bool useSystemCategories: false
        property bool sortFavoritesAlphabetically: false
    }
    QtObject {
        id: cfg
        property int sortMode: 2
        property bool useSystemCategories: true
        property bool sortFavoritesAlphabetically: true
        property bool searchShowsHidden: true
    }

    function test_modelSyncPushesSortAndCategoriesOnly() {
        const c = Qt.createComponent("../../package/contents/ui/controllers/ModelConfigSync.qml")
        verify(c.status === Component.Ready, c.errorString())
        // No searchShowsHidden here: writing it would throw - the search
        // toggle is the controller's.
        const s = createTemporaryObject(c, testCase, { appsModel: model, cfg: cfg })
        s.sync()
        compare(model.sortMode, 2)
        compare(model.useSystemCategories, true)
        compare(model.sortFavoritesAlphabetically, true)
    }
}
