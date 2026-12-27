/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The hint in an open folder, "swipe right or press Esc to go back" (QA
    2026-12-15, QA14): shown in a folder until learned; a swipe back or its
    close button puts it away for good; never at the top level.
*/

import QtQuick
import QtQuick.Window
import QtTest

import "../../package/contents/ui/widgets"

TestCase {
    id: testCase
    name: "SwipeBackHint"
    when: windowShown

    Window {
        width: 500
        height: 400
        visible: true
        Item {
            id: stage
            anchors.fill: parent
        }
    }

    TextMetrics { id: metrics }

    // LaunchStateStore's part the hint uses.
    Component {
        id: stateComponent
        QtObject {
            property bool swipeBackLearned: false
            property int learnCalls: 0
            function learnSwipeBack() {
                learnCalls++
                swipeBackLearned = true
            }
        }
    }

    Component {
        id: sceneComponent
        Item {
            anchors.fill: parent
            property alias swipe: folderSwipe
            property alias hint: hint
            required property var store
            PageSwipe {
                id: folderSwipe
                anchors.fill: parent
            }
            SwipeBackHint {
                id: hint
                swipe: folderSwipe
                folderOpen: folderSwipe.canGoBack
                launchState: store
            }
        }
    }

    function makeScene(learned) {
        const store = createTemporaryObject(stateComponent, testCase, {swipeBackLearned: learned})
        const scene = createTemporaryObject(sceneComponent, stage, {store: store})
        return {store: store, scene: scene, hint: scene.hint, swipe: scene.swipe}
    }

    function findCloseButton(item) {
        if (item.icon && item.icon.name === "dialog-close" && item.clicked !== undefined)
            return item
        for (let i = 0; i < item.children.length; ++i) {
            const found = findCloseButton(item.children[i])
            if (found)
                return found
        }
        return null
    }

    function test_shownInAFolderOnly() {
        const s = makeScene(false)
        verify(!s.hint.visible, "not at the top level")
        s.swipe.canGoBack = true
        verify(s.hint.visible, "in a folder")
        verify(s.hint.text.indexOf("Esc") >= 0, s.hint.text)
        verify(s.hint.room > 0, "the grid keeps room for it")
        // One line, not a word a line (its implicit width is the longest
        // word's), and framed: the style draws no frame in a Plasma popup.
        metrics.font = s.hint.font
        metrics.text = s.hint.text
        verify(s.hint.width > metrics.advanceWidth, s.hint.width + " for a text of " + metrics.advanceWidth)
        verify(s.hint.background && s.hint.background.border.width > 0, "framed")
        s.swipe.canGoBack = false
        verify(!s.hint.visible)
        compare(s.store.learnCalls, 0, "leaving the folder is no learning")
        compare(s.hint.room, 0)
    }

    function test_learnedIsNotShown() {
        const s = makeScene(true)
        s.swipe.canGoBack = true
        verify(!s.hint.visible)
    }

    function test_aSwipeBackLearnsIt() {
        const s = makeScene(false)
        s.swipe.canGoBack = true
        s.swipe.backRequested()
        verify(s.store.swipeBackLearned)
        verify(!s.hint.visible)
    }

    // Paging back to the tab before is no folder's: nothing learned.
    function test_pagingTabsDoesNotLearnIt() {
        const s = makeScene(false)
        s.hint.folderOpen = false
        s.swipe.canGoBack = true
        s.swipe.backRequested()
        compare(s.store.learnCalls, 0)
    }

    function test_theCloseButtonLearnsIt() {
        const s = makeScene(false)
        s.swipe.canGoBack = true
        waitForRendering(s.hint)
        const close = findCloseButton(s.hint)
        verify(close, "the close button")
        mouseClick(close)
        verify(!s.hint.visible)
        compare(s.store.learnCalls, 1)
        verify(s.store.swipeBackLearned)
    }

    // Hidden with what holds it - another tab, the favourites put away -
    // the hint is not closed: still to learn.
    function test_hiddenWithItsParentIsNotLearned() {
        const s = makeScene(false)
        s.swipe.canGoBack = true
        verify(s.hint.visible)
        s.scene.visible = false
        compare(s.store.learnCalls, 0)
        s.scene.visible = true
        verify(s.hint.visible, "back with its parent")
    }

    function test_aRightToLeftLayoutSaysLeft() {
        const s = makeScene(false)
        s.swipe.mirrored = true
        s.swipe.canGoBack = true
        verify(s.hint.text.indexOf("left") >= 0, s.hint.text)
        // And the arrow points left too (review 2026-12-27, F26-DS).
        compare(s.hint.icon.name, "dev.xarbit.appgrid.swipe-back-rtl-symbolic")
        s.swipe.mirrored = false
        compare(s.hint.icon.name, "dev.xarbit.appgrid.swipe-back-symbolic")
    }
}
