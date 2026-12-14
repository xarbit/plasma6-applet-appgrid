/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The two config push paths: PlasmoidConfigSync (search toggles, update
    checks, activities - on start and on every change) and ModelConfigSync
    (sort and categories, on open) - each key pushed once, by one of them
    (review 2026-12-13, E5-DS, E8-DS).
*/

import QtQuick
import QtTest

TestCase {
    id: testCase
    name: "ConfigSyncs"

    property var calls: []

    QtObject {
        id: configuration
        property bool checkForUpdates: true
        property bool searchUsesFrecency: false
        property bool searchShowsHidden: false
        property bool searchDescribesByGenericName: true
        property bool enableActivities: false
    }
    QtObject {
        id: checker
        property bool enabled: false
    }
    QtObject {
        id: bridge
        function setSearchUsesFrecency(v) { testCase.calls.push("frecency " + v) }
        function setSearchShowsHidden(v) { testCase.calls.push("hidden " + v) }
        function setSearchDescribesByGenericName(v) { testCase.calls.push("generic " + v) }
        function setActivityScopingEnabled(v) { testCase.calls.push("activities " + v) }
    }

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

    function test_plasmoidSyncPushesOnStartAndOnChange() {
        const c = Qt.createComponent("../../package/contents/ui/controllers/PlasmoidConfigSync.qml")
        verify(c.status === Component.Ready, c.errorString())
        calls = []
        const s = createTemporaryObject(c, testCase, { configuration: configuration, updateChecker: checker, bridge: bridge })
        verify(s)
        verify(checker.enabled)
        compare(calls.join("; "), "frecency false; hidden false; generic true; activities false")
        calls = []
        configuration.searchShowsHidden = true
        verify(calls.indexOf("hidden true") >= 0, calls.join("; "))
        configuration.searchShowsHidden = false
    }

    function test_modelSyncPushesSortAndCategoriesOnly() {
        const c = Qt.createComponent("../../package/contents/ui/controllers/ModelConfigSync.qml")
        verify(c.status === Component.Ready, c.errorString())
        // No searchShowsHidden here: writing it would throw - the search
        // toggle is PlasmoidConfigSync's.
        const s = createTemporaryObject(c, testCase, { appsModel: model, cfg: cfg })
        s.sync()
        compare(model.sortMode, 2)
        compare(model.useSystemCategories, true)
        compare(model.sortFavoritesAlphabetically, true)
    }
}
