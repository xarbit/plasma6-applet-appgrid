/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Launch routing lifted out of GridPanel: the single/bulk launch paths and the
    bulk-confirm threshold, over the controller's launch service. Pure logic —
    every UI side effect is a signal the panel handles, so this stays free of the
    search field and the confirm dialogs:

      * launchCloseRequested  — close the launcher after an app launch; the
                                daemon window holds focus until the app has
                                raised itself (#237)
      * closeRequested        — close the launcher after a runner ran
      * substitutionRequested — put the text a runner asked for (the
                                calculator's answer) into the search field
      * bulkLaunchConfirmRequested — above the threshold, ask before launching
                                     (fromFolder: a folder's "Launch All")

    Injected appsModel / searchModel / plasmoidBridge so it tests with stubs.
*/

import QtQuick

QtObject {
    id: root

    property var appsModel: null
    property var searchModel: null
    property var plasmoidBridge: null

    signal launchCloseRequested()
    signal closeRequested()
    signal substitutionRequested(string text, int cursorPosition)
    signal bulkLaunchConfirmRequested(var sids, bool fromFolder)

    // Direct fire below the threshold (typical workflow bundles are 2-3 apps);
    // at/above it we prompt, because launching e.g. all 80 installed apps would
    // be an irrecoverable surprise.
    readonly property int bulkLaunchConfirmThreshold: 4

    // KRunner's request for the search text (review 2026-12-14, B2-GLM).
    property Connections _runnerText: Connections {
        target: root.plasmoidBridge ? root.plasmoidBridge.runner : null
        ignoreUnknownSignals: true
        function onQueryStringChangeRequested(text, cursorPosition) {
            root.substitutionRequested(text, cursorPosition)
        }
    }

    function launchApp(index) {
        if (!appsModel || index < 0)
            return
        if (_launchOneBySid(appsModel.get(index).storageId))
            launchCloseRequested()
    }

    function launchAppByStorageId(sid) {
        if (!appsModel || !sid)
            return
        if (_launchOneBySid(sid))
            launchCloseRequested()
    }

    function launchSearchResult(index) {
        var item = searchModel.get(index)
        // A row gone by the time it is chosen launches nothing: the model
        // gives no row an empty map ({}), not null - its fields undefined,
        // it ran the runners' first row.
        if (!item || item.resultType === undefined)
            return
        if (item.resultType === "app") {
            launchApp(item.sourceIndex)
            return
        }
        // A runner row that is an installed app (KRunner's services runner):
        // launched as the app, so KActivities counts it (the recents, Most
        // Used) like any other launch. A jump-list action row stays the
        // runner's.
        if (item.storageId && item.isRunnerAction !== true) {
            if (_launchOneBySid(item.storageId))
                launchCloseRequested()
            return
        }
        // A runner that puts its answer in the field (the calculator) asks
        // for it while it runs, and run() returns false: the launcher stays
        // open (see _runnerText).
        if (plasmoidBridge.runner.run(item.sourceIndex))
            closeRequested()
    }

    // One launch step, shared by every path: the launch service starts it and
    // reports an app launch to KActivities (the recents, Most Used). False when
    // the id resolves to nothing (the app was removed since the row was built):
    // the launcher then stays open rather than close on nothing (review
    // 2026-12-13, C8-DS).
    function _launchOneBySid(sid) {
        return !!sid && plasmoidBridge.launchService.launch(sid)
    }

    // Launch @p sids: a selection, or a folder's apps when @p fromFolder.
    function requestBulkLaunch(sids, fromFolder = false) {
        if (!sids || sids.length === 0)
            return
        if (sids.length >= bulkLaunchConfirmThreshold)
            bulkLaunchConfirmRequested(sids, fromFolder)
        else
            runBulkLaunch(sids)
    }

    function runBulkLaunch(sids) {
        // What it uses (review 2026-12-15, E7-SO: it checked the apps model).
        if (!plasmoidBridge)
            return
        // _launchOneBySid does not close; run it per sid then close once - and
        // only when something started, as a single launch does (review
        // 2026-12-14, E3-DS).
        let launched = false
        for (let i = 0; i < sids.length; ++i)
            launched = _launchOneBySid(sids[i]) || launched
        if (launched)
            launchCloseRequested()
    }

    function runBulkHide(sids) {
        if (!appsModel)
            return
        for (let i = 0; i < sids.length; ++i)
            appsModel.hideByStorageId(sids[i])
    }
}
