/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    What a grid that drills into folders sits on, the favourites' and the
    menu's alike (review 2026-12-15, F15-SO): the sideways swipe under it
    and the hint over its bottom. A swipe back climbs out of the open
    folder (folderBackRequested); at the top level it pages to the tab
    before or after (pageRequested: -1 back, +1 forward). The grid is its
    content: give the grid `pageSwipe: <this>.swipe` and
    `bottomMargin: <this>.hintRoom`.
*/

import QtQuick

import "../widgets"

Item {
    id: drillHost

    // A folder is open: a swipe back goes up a level, not to a tab.
    property bool folderOpen: false
    // A tab before / after the shown one.
    property bool canPageBack: false
    property bool canPageForward: false
    // The controller's LaunchStateStore, for the hint.
    property var launchState: null

    signal folderBackRequested()
    signal pageRequested(int step)

    readonly property alias swipe: folderSwipe
    // What the grid keeps free below its last row for the hint.
    readonly property alias hintRoom: folderHint.room

    // Swipe or two-finger scroll left to right: out of the folder, the
    // grid sliding along; at the top level, to the tab before or after.
    PageSwipe {
        id: folderSwipe
        anchors.fill: parent
        canGoBack: drillHost.folderOpen || drillHost.canPageBack
        canGoForward: !drillHost.folderOpen && drillHost.canPageForward
        onBackRequested: {
            if (drillHost.folderOpen)
                drillHost.folderBackRequested()
            else
                drillHost.pageRequested(-1)
        }
        onForwardRequested: drillHost.pageRequested(1)
    }

    // Over the content, which is declared after it.
    SwipeBackHint {
        id: folderHint
        z: 1
        swipe: folderSwipe
        folderOpen: drillHost.folderOpen
        launchState: drillHost.launchState
    }
}
