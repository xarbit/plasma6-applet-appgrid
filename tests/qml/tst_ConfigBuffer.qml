/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Coverage for configbuffer.js — the buffer/apply value math behind the
    standalone settings window (ConfigWindow.qml). The headline case is the
    concurrent-write race (#4): the launcher live-writes hiddenApps (right-click
    "Hide Application") while the settings window is open; Apply must NOT clobber
    that with the stale buffer value. Plain JS stand-ins stand in for the
    live/buffer AppGridConfig (each setting is `obj[key]`).
*/

import QtQuick
import QtTest
import "../../package/contents/ui/js/configbuffer.js" as ConfigBuffer

TestCase {
    name: "ConfigBuffer"

    readonly property var keys: ["gridColumns", "hiddenApps", "sortMode"]
    readonly property var emptyDefaults: ({ "hiddenApps": [] })

    function _live() { return ({ gridColumns: 6, hiddenApps: ["a"], sortMode: 0 }) }
    function _json(v) { return JSON.stringify(v) }

    // sync copies live -> buffer and returns a baseline equal to live.
    // A key whose live value is undefined baselines as null, not a throw
    // (E12-GLM).
    function test_snapshotOfUndefinedIsNull() {
        var baseline = ConfigBuffer.syncFromLive(({}), ({ missing: undefined }), ["missing"])
        compare(baseline.missing, null)
    }

    function test_syncCopiesAndBaselines() {
        var live = _live(), buffer = ({})
        var baseline = ConfigBuffer.syncFromLive(buffer, live, keys)
        compare(buffer.gridColumns, 6)
        compare(_json(buffer.hiddenApps), _json(["a"]))
        compare(_json(baseline), _json(live))
    }

    // dirty is false straight after a sync, true once the buffer diverges.
    function test_dirtyTracksBufferVsLive() {
        var live = _live(), buffer = ({})
        ConfigBuffer.syncFromLive(buffer, live, keys)
        verify(!ConfigBuffer.isDirty(buffer, live, keys), "clean after sync")
        buffer.gridColumns = 8
        verify(ConfigBuffer.isDirty(buffer, live, keys), "dirty after edit")
    }

    // The race (#4): user edits gridColumns; the launcher concurrently appends
    // to live.hiddenApps. Apply writes ONLY the user-edited key, so the
    // concurrent hide survives instead of being reverted to the buffer value.
    function test_applyPreservesConcurrentLiveWrite() {
        var live = _live(), buffer = ({})
        var baseline = ConfigBuffer.syncFromLive(buffer, live, keys)

        buffer.gridColumns = 8                 // user edit in the settings window
        live.hiddenApps = ["a", "b"]           // launcher hides "b" meanwhile

        var applied = ConfigBuffer.applyChanged(buffer, live, baseline, keys)

        compare(_json(applied), _json(["gridColumns"]), "only the edited key applied")
        compare(live.gridColumns, 8, "user edit committed")
        compare(_json(live.hiddenApps), _json(["a", "b"]),
                "concurrent hide preserved, not clobbered by stale buffer")
    }

    // A key the user DID edit is committed even if it is one both sides touch.
    function test_applyCommitsEditedSharedKey() {
        var live = _live(), buffer = ({})
        var baseline = ConfigBuffer.syncFromLive(buffer, live, keys)
        buffer.hiddenApps = ["a", "z"]         // user unhid nothing, added z
        var applied = ConfigBuffer.applyChanged(buffer, live, baseline, keys)
        compare(_json(applied), _json(["hiddenApps"]))
        compare(_json(live.hiddenApps), _json(["a", "z"]))
    }

    // Nothing applied when the buffer matches the baseline (no user edits).
    function test_applyNoopWhenUnchanged() {
        var live = _live(), buffer = ({})
        var baseline = ConfigBuffer.syncFromLive(buffer, live, keys)
        var applied = ConfigBuffer.applyChanged(buffer, live, baseline, keys)
        compare(applied.length, 0)
    }

    // defaultFor / atDefaults / loadDefaults: emptyDefaults override wins,
    // otherwise the generated defaultXValue mirror on the buffer is used.
    function test_defaultsViaTableAndGeneratedMirror() {
        var buffer = ({
            gridColumns: 6, hiddenApps: ["a"], sortMode: 2,
            defaultGridColumnsValue: 7, defaultSortModeValue: 0
        })
        compare(ConfigBuffer.defaultFor(buffer, "gridColumns", emptyDefaults), 7)
        compare(_json(ConfigBuffer.defaultFor(buffer, "hiddenApps", emptyDefaults)), _json([]))
        verify(!ConfigBuffer.atDefaults(buffer, keys, emptyDefaults), "not at defaults yet")

        ConfigBuffer.loadDefaults(buffer, keys, emptyDefaults)
        compare(buffer.gridColumns, 7)
        compare(buffer.sortMode, 0)
        compare(_json(buffer.hiddenApps), _json([]))
        verify(ConfigBuffer.atDefaults(buffer, keys, emptyDefaults), "at defaults after load")
    }

    // A text key whose default is empty has no generated mirror; Defaults
    // still clears it (review 2026-12-14, F12-DS).
    function test_emptyTextDefaultWithoutMirror() {
        var buffer = ({ searchPlaceholder: "Find…", gridColumns: 9, defaultGridColumnsValue: 5 })
        var k = ["searchPlaceholder", "gridColumns"]
        ConfigBuffer.loadDefaults(buffer, k, {})
        compare(buffer.searchPlaceholder, "")
        compare(buffer.gridColumns, 5)
        verify(ConfigBuffer.atDefaults(buffer, k, {}))
    }

    // The baseline snapshot detaches list values: mutating the live list in
    // place must not retroactively change a snapshot taken earlier.
    function test_snapshotDetachesLists() {
        var live = _live()
        var snap = ConfigBuffer.snapshot(live, keys)
        live.hiddenApps.push("mutated-in-place")
        compare(_json(snap.hiddenApps), _json(["a"]), "snapshot unaffected by in-place mutation")
    }

    // The widget's button and shortcut go to the plasmoid as a map: only the
    // keys the user changed, and nothing while the widget's own settings
    // have not come in - the buffer then holds defaults, or another
    // widget's values, and sending them cleared a panel button's icon and
    // shortcut, or gave one widget another's shortcut (review 2026-12-15,
    // D2-OP).
    function test_aWidgetUpdateCarriesOnlyTheChangedKeys() {
        const keys = ["icon", "menuLabel", "globalShortcut"]
        const baseline = { icon: "start-here-kde", menuLabel: "", globalShortcut: "Alt+F1" }
        const buffer = { icon: "start-here-kde", menuLabel: "Apps", globalShortcut: "Alt+F1" }
        compare(ConfigBuffer.widgetUpdate(buffer, baseline, keys, true), { menuLabel: "Apps" })
        compare(ConfigBuffer.widgetUpdate(buffer, buffer, keys, true), null, "nothing changed")
        compare(ConfigBuffer.widgetUpdate(buffer, baseline, keys, false), null, "the widget's settings are not known")
    }
}
