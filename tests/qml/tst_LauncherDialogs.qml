/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Coverage for LauncherDialogs.qml: an accepted confirmation hands the host
    exactly what it was asked to confirm, and a rename reaches the folder
    model only with a non-empty name.
*/

import QtQuick
import QtTest
import org.kde.kirigami as Kirigami

TestCase {
    id: testCase
    name: "LauncherDialogs"
    width: 400
    height: 400
    when: windowShown

    // No dialog sizes itself in a loop: the group dialog's icon-kind combo
    // box did, once it was Plasma's (seen in a real session's journal).
    function init() {
        failOnWarning(/Binding loop/)
    }

    QtObject {
        id: foldersStub
        property var renamed: []
        function folderName(fid) { return "Old" }
        function renameFolder(fid, name) { renamed.push(fid + "=" + name) }
    }

    SignalSpy { id: launchSpy; signalName: "bulkLaunchAccepted" }
    SignalSpy { id: hideSpy; signalName: "bulkHideAccepted" }

    function make() {
        var c = Qt.createComponent("../../package/contents/ui/widgets/LauncherDialogs.qml")
        verify(c.status === Component.Ready, "load error: " + c.errorString())
        var d = createTemporaryObject(c, testCase, { width: 400, height: 400, favoritesGroupedModel: foldersStub })
        launchSpy.target = d; hideSpy.target = d
        launchSpy.clear(); hideSpy.clear()
        return d
    }

    // The dialogs are popups, held in the item's data, not its children.
    function dialog(d, name) {
        for (let i = 0; i < d.data.length; ++i) {
            if (d.data[i].objectName === name)
                return d.data[i]
        }
        return null
    }

    function test_acceptedConfirmationsCarryTheirItems() {
        var d = make()
        d.confirmBulkLaunch(["a", "b", "c", "d"])
        dialog(d, "bulkLaunchDialog").accept()
        compare(launchSpy.count, 1)
        compare(launchSpy.signalArguments[0][0].length, 4)

        // A folder's "Launch All" goes through the same dialog, titled for it.
        d.confirmBulkLaunch(["x", "y"], true)
        compare(dialog(d, "bulkLaunchDialog").title, "Launch all in group?")
        dialog(d, "bulkLaunchDialog").accept()
        compare(launchSpy.count, 2)
        compare(launchSpy.signalArguments[1][0].join(","), "x,y")
        d.confirmBulkLaunch(["a"])
        compare(dialog(d, "bulkLaunchDialog").title, "Launch all selected?")
        dialog(d, "bulkLaunchDialog").reject()

        d.confirmBulkHide(["h"])
        dialog(d, "bulkHideDialog").accept()
        compare(hideSpy.count, 1)
        compare(hideSpy.signalArguments[0][0][0], "h")
    }

    function test_rejectedConfirmationDoesNothing() {
        var d = make()
        d.confirmBulkLaunch(["a"])
        dialog(d, "bulkLaunchDialog").reject()
        compare(launchSpy.count, 0)
    }

    function test_renameNeedsAName() {
        var d = make()
        foldersStub.renamed = []
        var rename = dialog(d, "renameFolderDialog")
        d.renameFolder("f1")
        var field = findChild(rename.contentItem, "nameField") || rename.contentItem
        compare(field.text, "Old")
        tryCompare(rename, "opened", true) // the buttons are off while it opens
        field.text = "  "
        verify(!rename.standardButton(Kirigami.Dialog.Ok).enabled, "no name, no OK (review 2026-12-14, F26-DS)")
        rename.accept()
        compare(foldersStub.renamed.length, 0)

        d.renameFolder("f1")
        field.text = "Games"
        rename.accept()
        compare(foldersStub.renamed.join(","), "f1=Games")
    }

    // A name asked for anything, titled for it; a yes before a change of the
    // menu, nothing on Cancel.
    function test_askNameAndConfirm() {
        var d = make()
        var named = []
        d.askName("New Group", "", name => named.push(name))
        var ask = dialog(d, "renameFolderDialog")
        compare(ask.title, "New Group")
        var field = findChild(ask.contentItem, "nameField") || ask.contentItem
        compare(field.text, "")
        field.text = "Retro"
        ask.accept()
        compare(named, ["Retro"])

        var said = 0
        d.confirm("Delete?", "It goes.", () => ++said)
        var confirmation = dialog(d, "confirmDialog")
        compare(confirmation.title, "Delete?")
        compare(confirmation.subtitle, "It goes.")
        confirmation.reject()
        compare(said, 0)
        d.confirm("Delete?", "It goes.", () => ++said)
        confirmation.accept()
        compare(said, 1)
        // The button says what it does, not OK (review 2026-12-20, U4).
        compare(confirmation.customFooterActions[0].text, "OK")
        confirmation.reject()
        d.confirm("Delete?", "It goes.", () => ++said, "Delete Category", "edit-delete")
        compare(confirmation.customFooterActions[0].text, "Delete Category")
        compare(confirmation.customFooterActions[0].icon.name, "edit-delete")
        confirmation.customFooterActions[0].trigger()
        compare(said, 2)
    }

    // "Edit…": a group's name and icon in one dialog, inside the launcher -
    // the theme's icons by kind, searched by name, symbolic ones or not; the
    // chosen one marked; no OK without a name.
    // closeAll: none open, and none of them did what OK would have (the
    // launcher closed with the icon chooser open, and it was there the next
    // time - owner, 2026-12-23).
    function test_closeAllClosesWithoutDoingIt() {
        var d = make()
        var done = []
        d.editGroup("New Category", "Games", "games", () => ["games"], name => done.push(name))
        tryCompare(dialog(d, "editGroupDialog"), "opened", true)
        d.closeAll()
        tryCompare(dialog(d, "editGroupDialog"), "visible", false)
        d.confirm("Delete?", "", () => done.push("deleted"), "Delete", "edit-delete")
        tryCompare(dialog(d, "confirmDialog"), "opened", true)
        d.closeAll()
        tryCompare(dialog(d, "confirmDialog"), "visible", false)
        d.renameFolder("f1")
        tryCompare(dialog(d, "renameFolderDialog"), "opened", true)
        d.closeAll()
        tryCompare(dialog(d, "renameFolderDialog"), "visible", false)
        compare(done, [])
        compare(foldersStub.renamed, [])
    }

    function test_editAGroup() {
        var d = make()
        var done = []
        const iconsOf = context => context === 0 ? ["applications-games", "games", "games-symbolic", "QtCreator"] : ["kind" + context]
        d.editGroup("Edit Group", "Games", "games", iconsOf, (name, icon) => done.push(name + "|" + icon))
        var edit = dialog(d, "editGroupDialog")
        verify(edit)
        tryCompare(edit, "opened", true)
        compare(edit.title, "Edit Group")
        var name = findChild(edit.contentItem, "editNameField")
        var search = findChild(edit.contentItem, "iconSearchField")
        var kind = findChild(edit.contentItem, "iconContext")
        verify(name && search && kind)
        compare(name.text, "Games")
        compare(edit.chosenIcon, "games")
        // The chosen one current, in view; arrows choose; the cell says it
        // is selected (review 2026-12-20, U10).
        const grid = findChild(edit.contentItem, "iconGrid")
        compare(grid.currentIndex, 1)
        verify(grid.activeFocusOnTab)
        grid.forceActiveFocus()
        grid.moveCurrentIndexRight()
        compare(edit.chosenIcon, "games-symbolic")
        tryVerify(() => grid.currentItem && grid.currentItem.Accessible.selected)
        grid.moveCurrentIndexLeft()
        compare(edit.chosenIcon, "games")
        name.forceActiveFocus()
        compare(findChild(edit.contentItem, "editGroupNote").visible, false, "no note asked")
        compare(edit.shownIcons.length, 4, "every kind at first")
        edit.symbolic = 1
        compare(edit.shownIcons, ["games-symbolic"], "only symbolic")
        edit.symbolic = 2
        compare(edit.shownIcons.length, 3, "no symbolic")
        edit.symbolic = 0
        search.text = "creator"
        compare(edit.shownIcons, ["QtCreator"], "by name, case aside")
        edit.chosenIcon = edit.shownIcons[0]
        kind.currentIndex = kind.indexOfValue(6)
        kind.activated(kind.currentIndex)
        search.text = ""
        compare(edit.shownIcons, ["kind6"], "the kind chosen: Categories")
        name.text = "  "
        verify(!edit.standardButton(Kirigami.Dialog.Ok).enabled, "no name, no OK")
        name.text = "Spiele"
        edit.accept()
        compare(done, ["Spiele|QtCreator"])
        // A note under the name, where one is given (U11).
        d.editGroup("Edit", "Games", "games", iconsOf, () => {}, "Translations go.")
        tryCompare(edit, "opened", true)
        const note = findChild(edit.contentItem, "editGroupNote")
        verify(note.visible)
        compare(note.text, "Translations go.")
        edit.reject()
    }
}
