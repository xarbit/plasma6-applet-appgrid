/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Coverage for LaunchCoordinator — the single/bulk launch routing extracted
    from GridPanel. Stubs stand in for appsModel / searchModel / plasmoidBridge;
    SignalSpy captures the UI side effects the panel handles (close, the
    calculator substitution paste, the above-threshold bulk-launch confirm).
*/

import QtQuick
import QtTest

import "../../package/contents/ui/controllers"

TestCase {
    id: testCase
    name: "LaunchCoordinator"
    when: windowShown

    property var launchedSids: []
    property var hiddenSids: []
    // searchModel.get() result + bridge return values, set per test.
    property var nextItem: null
    property string nextSubst: ""
    property bool nextRunResult: false

    function _reset() {
        launchedSids = []; hiddenSids = []
        nextItem = null; nextSubst = ""; nextRunResult = false
        closeSpy.clear(); launchCloseSpy.clear(); substSpy.clear(); confirmSpy.clear()
    }

    QtObject {
        id: appsModelStub
        function get(i) { return ({ storageId: "sid-" + i }) }
        function hideByStorageId(sid) { testCase.hiddenSids.push(sid) }
    }
    QtObject {
        id: searchModelStub
        function get(i) { return testCase.nextItem }
    }
    QtObject {
        id: bridgeStub
        readonly property var launchService: ({
            launch: function(sid) { testCase.launchedSids.push(sid); return sid !== "gone" }
        })
        // KRunner's model: a run that asks for the search text emits it
        // and returns false.
        readonly property QtObject runner: QtObject {
            signal queryStringChangeRequested(string text, int cursorPosition)
            property var ran: []
            function run(i) {
                ran.push(i)
                if (testCase.nextSubst.length > 0) {
                    queryStringChangeRequested(testCase.nextSubst, testCase.nextSubst.length)
                    return false
                }
                return testCase.nextRunResult
            }
        }
    }

    LaunchCoordinator {
        id: coord
        appsModel: appsModelStub
        searchModel: searchModelStub
        plasmoidBridge: bridgeStub
    }

    SignalSpy { id: closeSpy; target: coord; signalName: "closeRequested" }
    // App launches close through launchCloseRequested, so the standalone window
    // can hold focus until the launched app raises itself (#237).
    SignalSpy { id: launchCloseSpy; target: coord; signalName: "launchCloseRequested" }
    SignalSpy { id: substSpy; target: coord; signalName: "substitutionRequested" }
    SignalSpy { id: confirmSpy; target: coord; signalName: "bulkLaunchConfirmRequested" }

    // launchApp: launch the row's storageId through the service, request close.
    function test_launchApp() {
        _reset()
        coord.launchApp(3)
        compare(launchedSids.join(","), "sid-3", "launched the storageId")
        compare(launchCloseSpy.count, 1, "closed once, as a launch")
        compare(closeSpy.count, 0, "not through the plain close")
    }

    // launchApp guards against a negative index (keyboard Enter with no
    // selection) — no launch, no close.
    function test_launchAppIgnoresNegativeIndex() {
        _reset()
        coord.launchApp(-1)
        compare(launchedSids.length, 0)
        compare(closeSpy.count, 0)
        compare(launchCloseSpy.count, 0)
    }

    // launchAppByStorageId: launch by sid, then close.
    function test_launchAppByStorageId() {
        _reset()
        coord.launchAppByStorageId("alpha")
        compare(launchedSids.join(","), "alpha")
        compare(launchCloseSpy.count, 1)
        compare(closeSpy.count, 0)
    }

    // An id that resolves to nothing (app removed) keeps the launcher open.
    function test_aLaunchOfNothingDoesNotClose() {
        _reset()
        coord.launchAppByStorageId("gone")
        compare(launchedSids.join(","), "gone")
        compare(launchCloseSpy.count, 0)
    }

    // A runner row that is an installed app launches as the app - recorded
    // like one - not through the runner (B2-DS).
    function test_aRunnerAppRowLaunchesAsTheApp() {
        _reset()
        testCase.nextItem = ({ resultType: "runner", sourceIndex: 2, storageId: "org.kde.kate.desktop" })
        coord.launchSearchResult(0)
        compare(launchedSids.join(","), "org.kde.kate.desktop")
        compare(launchCloseSpy.count, 1)
    }

    // A jump-list action row carries its app's storageId but stays the
    // runner's: it runs the action, it does not launch the app (review
    // 2026-12-15, E7-SO).
    function test_anActionRowStaysTheRunners() {
        _reset()
        testCase.nextItem = ({ resultType: "runner", sourceIndex: 2, storageId: "org.kde.kate.desktop", isRunnerAction: true })
        testCase.nextRunResult = true
        coord.launchSearchResult(0)
        compare(launchedSids.length, 0, "the app was not launched")
        compare(closeSpy.count, 1, "the runner ran it")
    }

    // A row gone by the time it is chosen launches nothing: the real
    // model hands no row an empty map, as here - not null.
    function test_aGoneRowDoesNothing() {
        _reset()
        bridgeStub.runner.ran = []
        testCase.nextItem = ({})
        coord.launchSearchResult(7)
        compare(launchedSids.length, 0)
        compare(bridgeStub.runner.ran.length, 0, "no runner row run")
        compare(closeSpy.count, 0)
        compare(launchCloseSpy.count, 0)
    }

    // A search result of type "app" launches the app at its source row.
    function test_launchSearchResultApp() {
        _reset()
        testCase.nextItem = ({ resultType: "app", sourceIndex: 5 })
        coord.launchSearchResult(0)
        compare(launchedSids.join(","), "sid-5", "launched the app's storageId")
        compare(launchCloseSpy.count, 1)
        compare(closeSpy.count, 0)
    }

    // A runner result with a substitution (calculator) pastes back into the
    // field via the signal and does NOT close or launch.
    function test_launchSearchResultSubstitution() {
        _reset()
        testCase.nextItem = ({ resultType: "runner", sourceIndex: 2 })
        testCase.nextSubst = "1234"
        coord.launchSearchResult(0)
        compare(substSpy.count, 1, "substitution emitted")
        compare(substSpy.signalArguments[0][0], "1234", "with the substitution text")
        compare(substSpy.signalArguments[0][1], 4, "with KRunner's cursor")
        compare(closeSpy.count, 0, "did not close")
        compare(launchedSids.length, 0)
    }

    // A runner result that runs (no substitution) closes the launcher.
    function test_launchSearchResultRunnerCloses() {
        _reset()
        testCase.nextItem = ({ resultType: "runner", sourceIndex: 2 })
        testCase.nextSubst = ""
        testCase.nextRunResult = true
        coord.launchSearchResult(0)
        compare(closeSpy.count, 1, "closed after the runner ran")
        compare(launchCloseSpy.count, 0, "a runner is not an app launch")
    }

    // A batch that started nothing (every app removed) stays open, as one
    // launch of nothing does (review 2026-12-14, E3-DS).
    function test_aBulkLaunchOfNothingDoesNotClose() {
        _reset()
        coord.requestBulkLaunch(["gone", "gone"])
        compare(launchCloseSpy.count, 0)
    }

    // A bulk launch needs the launch service, not the apps model (review
    // 2026-12-15, E7-SO).
    function test_aBulkLaunchNeedsNoAppsModel() {
        _reset()
        coord.appsModel = null
        coord.runBulkLaunch(["a"])
        coord.appsModel = appsModelStub
        compare(launchedSids.join(","), "a")
    }

    // Below the confirm threshold (4), requestBulkLaunch fires immediately:
    // one launch per sid, one close.
    function test_requestBulkLaunchBelowThreshold() {
        _reset()
        coord.requestBulkLaunch(["a", "b", "c"])
        compare(launchedSids.join(","), "a,b,c")
        compare(launchCloseSpy.count, 1, "closed once for the whole batch")
        compare(closeSpy.count, 0)
        compare(confirmSpy.count, 0, "no confirm prompt below threshold")
    }

    // At/above the threshold it prompts and launches NOTHING — the guard
    // against opening dozens of apps by accident.
    function test_requestBulkLaunchAboveThresholdPrompts() {
        _reset()
        coord.requestBulkLaunch(["a", "b", "c", "d"]) // 4 == threshold
        compare(confirmSpy.count, 1, "confirm requested")
        compare(confirmSpy.signalArguments[0][1], false, "a selection")
        coord.requestBulkLaunch(["a", "b", "c", "d"], true)
        compare(confirmSpy.signalArguments[1][1], true, "a folder's apps")
        compare(launchedSids.length, 0, "nothing launched yet")
        compare(closeSpy.count, 0)
    }

    // runBulkHide hides each sid, no close (hiding keeps the launcher open).
    function test_runBulkHide() {
        _reset()
        coord.runBulkHide(["x", "y"])
        compare(hiddenSids.join(","), "x,y")
        compare(closeSpy.count, 0)
    }
}
