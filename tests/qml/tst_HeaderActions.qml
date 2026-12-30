/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Coverage for headeractions.js: the header's one list of actions, the
    built-in ones and the user's own - what is stored, 1.9's places read as
    the same look, and how many stand in the header.
*/

import QtQuick
import QtTest
import "../../package/contents/ui/js/headeractions.js" as HeaderActions

TestCase {
    name: "HeaderActions"

    readonly property var everything: ({ updateCheck: true, sleep: true, restart: true, shutdown: true, lock: true, logout: true,
                                         switchuser: true, hibernate: true, settings: true })

    function record(id, placement) {
        return { id: id, label: id, icon: "x", command: "true", runInTerminal: false, placement: placement || "bar" }
    }
    function read(list, customs, more) {
        return HeaderActions.state(Object.assign({ headerActions: list, customs: customs || [], universalBuild: true }, more || {}))
    }
    // "id" on, "-id" off.
    function names(rows) { return rows.map(r => (r.on === false ? "-" : "") + r.id).join(" ") }
    function look(list, customs, available) {
        const s = read(list, customs, { available: available || everything })
        const parts = HeaderActions.split(HeaderActions.shown(s.rows, available || everything), s.max)
        return names(parts.bar) + " | " + names(parts.menu)
    }

    function test_nothingStoredIsTheDefaults() {
        const s = read([])
        compare(names(s.rows), "updateCheck sleep restart shutdown lock logout switchuser hibernate settings pin")
        verify(s.auto)
        compare(s.max, 4)
    }

    function test_theOrderAndWhatIsOff() {
        compare(names(read(["lock", "sleep:off", "restart"]).rows),
                "lock -sleep restart updateCheck shutdown logout switchuser hibernate settings pin")
        // An unknown id is dropped, one twice counts once, a word nobody
        // knows is off.
        compare(names(read(["bogus", "lock", "lock:off", "sleep:xyz"]).rows).split(" ").slice(0, 2).join(" "), "lock -sleep")
    }

    // The user's own stand where they were put; one the list does not name
    // yet comes last.
    function test_theUsersOwnAmongThem() {
        const rows = read(["sleep", "custom-2", "restart", "custom-9"], [record("custom-1"), record("custom-2")]).rows
        compare(names(rows), "sleep custom-2 restart updateCheck shutdown lock logout switchuser hibernate settings pin custom-1")
        compare(rows[1].custom.id, "custom-2")
        compare(rows[0].custom, null)
        // A record that calls itself like a built-in one takes nothing from it.
        compare(read(["sleep"], [record("sleep")]).rows.filter(r => r.id === "sleep").length, 1)
        compare(read(["sleep"], [record("sleep")]).rows[0].custom, null)
    }

    function test_theUpdateButtonOnlyInUniversalBuilds() {
        verify(read(["updateCheck", "sleep"], [], { universalBuild: false }).rows.every(r => r.id !== "updateCheck"))
    }

    // A distribution's build has no update button; saving there keeps its
    // place and whether it was on.
    function test_whatThisBuildHasNotIsKept() {
        const saved = (list, change) => {
            const s = read(list, [], { universalBuild: false })
            return HeaderActions.serialize(change ? change(s.rows) : s.rows, s.absent).headerActions.join(" ")
        }
        const rest = " restart shutdown logout switchuser hibernate settings pin"
        compare(saved(["sleep", "updateCheck:off", "lock"]), "sleep updateCheck:off lock" + rest)
        compare(saved(["updateCheck", "sleep", "lock"]), "updateCheck sleep lock" + rest)
        // It goes with the one it followed.
        compare(saved(["sleep", "updateCheck", "lock"], rows => [rows[1], rows[0]].concat(rows.slice(2))), "lock sleep updateCheck" + rest)
    }

    // --- 1.9's "id:bar", "id:menu" ---

    // In the order it showed: the bar's, the user's own after them, then the
    // menu's the same way. As many as fit, as everywhere; by hand, as many
    // as the bar had.
    function test_19sPlacesLookTheSame() {
        const list = ["lock:menu", "sleep:bar", "settings:off", "restart:menu", "shutdown:bar"]
        const s = read(list, [record("custom-1", "menu"), record("custom-2", "bar"), record("custom-3", "off")], { available: everything })
        verify(s.auto)
        compare(s.max, 3) // sleep, shutdown, custom-2; the update button is not counted
        compare(look(list, [record("custom-1", "menu"), record("custom-2", "bar"), record("custom-3", "off")]),
                "sleep shutdown updateCheck custom-2 | lock restart logout switchuser hibernate custom-1")
        compare(s.rows.filter(r => !r.on).map(r => r.id).join(" "), "settings custom-3")
    }
    // What the bar had and cannot run leaves no gap for the menu's first.
    function test_19sBarWithoutWhatCannotRun() {
        const list = ["sleep:bar", "custom-1", "restart:bar", "shutdown:bar", "lock:menu"]
        const customs = [Object.assign(record("custom-1", "bar"), { command: "" })]
        compare(look(list, customs, { restart: true, shutdown: true, lock: true }), "restart shutdown | lock")
    }
    // 1.9's own default list, should it be stored.
    function test_19sDefaultList() {
        compare(look(["updateCheck:bar", "sleep:bar", "restart:bar", "shutdown:bar", "lock:menu", "logout:menu", "switchuser:menu"]),
                "updateCheck sleep restart shutdown | lock logout switchuser hibernate settings")
    }

    // Saved, it is this version's list, and says the same.
    function test_savedAndReadAgain() {
        const customs = [record("custom-1", "menu"), record("custom-2", "bar")]
        const first = read(["lock:menu", "sleep:bar", "settings:off"], customs, { available: everything })
        const out = HeaderActions.serialize(first.rows)
        verify(out.headerActions.every(t => !/:(bar|menu)$/.test(t)))
        const again = read(out.headerActions, out.customHeaderActions, { auto: first.auto, max: first.max })
        compare(names(again.rows), names(first.rows))
        compare(again.auto, true)
        compare(again.max, first.max)
        compare(JSON.stringify(HeaderActions.serialize(again.rows)), JSON.stringify(out))
    }

    // --- what shows, and where ---

    function test_onlyWhatCanRunShows() {
        const rows = read(["custom-1", "sleep", "lock:off", "custom-2"],
                           [record("custom-1"), Object.assign(record("custom-2"), { command: "" })]).rows
        compare(names(HeaderActions.shown(rows, { sleep: true, lock: true })), "custom-1 sleep")
        compare(names(HeaderActions.shown(rows, null)), "custom-1")
    }

    function test_theFirstStandInTheHeader() {
        const rows = HeaderActions.shown(read(["sleep", "restart", "updateCheck", "lock"]).rows, { sleep: true, restart: true, lock: true, updateCheck: true })
        const parts = count => {
            const p = HeaderActions.split(rows, count)
            return names(p.bar) + " | " + names(p.menu)
        }
        compare(parts(2), "sleep restart updateCheck | lock")
        // The update button beside them, wherever it is in the list.
        compare(parts(0), "updateCheck | sleep restart lock")
        compare(parts(9), "sleep restart updateCheck lock | ")
    }

    // As many as fit, with room for the menu button while something is left
    // for it.
    function test_asManyAsFit() {
        const rows = ["a", "b", "c"].map(id => ({ id: id }))
        const fit = room => HeaderActions.fitting(rows, [30, 30, 30], 5, 20, room)
        compare(fit(100), 3) // 30+5+30+5+30, no menu
        compare(fit(99), 2)  // 30+5+30 +5+20
        compare(fit(89), 1)
        compare(fit(55), 1)
        compare(fit(54), 0)
        compare(fit(0), 0)
        // The update button takes its room first.
        compare(HeaderActions.fitting([{ id: "updateCheck" }].concat(rows), [30, 30, 30, 30], 5, 20, 135), 3)
        compare(HeaderActions.fitting([{ id: "updateCheck" }].concat(rows), [30, 30, 30, 30], 5, 20, 134), 2)
        compare(HeaderActions.fitting([], [], 5, 20, 100), 0)
    }

    // The search field keeps its share, and a width of its own in a narrow
    // popup.
    function test_theSearchKeepsItsShare() {
        const room = HeaderActions.room(1000, 10, 18)
        fuzzyCompare(room, 1000 * (1 - HeaderActions.SEARCH_SHARE) - 10, 0.001)
        verify(HeaderActions.SEARCH_SHARE > 0.5, "the search is the header's main part")
        compare(HeaderActions.room(200, 10, 18), 10)
        compare(HeaderActions.room(100, 10, 18), 0)
    }

    function test_theDefaultOrder() {
        const rows = read(["custom-1", "settings", "sleep:off", "updateCheck"], [record("custom-1")]).rows
        compare(names(HeaderActions.defaultOrder(rows)),
                "updateCheck -sleep restart shutdown lock logout switchuser hibernate settings pin custom-1")
    }

    function test_iconForKnownAndUnknown() {
        compare(HeaderActions.iconFor("sleep"), "system-suspend")
        compare(HeaderActions.iconFor("bogus"), "")
    }

    // One can stand apart from the others in a bar of their own, at the
    // left edge, in the middle or at the right edge; a word nobody knows is
    // none. Saved and read again, also for what this build has not.
    function test_thePositions() {
        const s = read(["lock", "pin", "sleep", "restart"], [], { positions: ["pin:right", "lock:left", "restart:center", "sleep:up", "bogus"] })
        compare(s.rows.filter(r => r.position).map(r => r.id + ":" + r.position), ["lock:left", "pin:right", "restart:center"])
        const out = HeaderActions.serialize(s.rows, s.absent)
        compare(out.headerActionPositions, ["lock:left", "pin:right", "restart:center"])
        const kept = read(["updateCheck", "lock"], [], { universalBuild: false, positions: ["updateCheck:left"] })
        compare(HeaderActions.serialize(kept.rows, kept.absent).headerActionPositions, ["updateCheck:left"])
    }

    // In a bar of their own: those together, and those apart at each
    // position; beside the search field all of them together.
    function test_byPosition() {
        const rows = [{ id: "a", position: "right" }, { id: "b", position: "" }, { id: "c", position: "left" },
                      { id: "d", position: "" }, { id: "e", position: "center" }]
        const p = HeaderActions.byPosition(rows, true)
        compare([p.group, p.left, p.center, p.right].map(names), ["b d", "c", "e", "a"])
        const beside = HeaderActions.byPosition(rows, false)
        compare([beside.group, beside.left, beside.center, beside.right].map(names), ["a b c d e", "", "", ""])
    }

    // The pin is a built-in one, on in a list that does not name it.
    function test_thePinIsThere() {
        compare(HeaderActions.iconFor("pin"), "window-pin")
        verify(read(["lock"]).rows.some(r => r.id === "pin" && r.on))
    }
}
