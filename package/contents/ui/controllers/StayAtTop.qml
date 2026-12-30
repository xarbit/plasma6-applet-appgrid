/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Keeps a list or grid that is at its top at its top when its header grows
    or shrinks after it was laid out.

    The header of a ListView or GridView (the recently used row) sits above
    its first item: when it grows, originY moves up, contentY stays, and the
    header ends up above the visible area. A cold start of the launcher fills
    the recents only once the apps have loaded, after the first layout, so
    without this the row showed only from the second open. A view the user
    has scrolled down is left where it is.

    A view put at its top while the launcher closes is pinned there until
    it opens (pin, settle): what the close resets - the search cleared,
    the grid's model back, the row shown again - can lay the view out
    after it was put there, with the row still nothing high, and it opened
    at the first row of apps with the row above it.

    A list whose rows differ in height (the category sections: headers,
    sub-headers, rows of apps) lays out the rows above the view from
    guesses; scrolled up fast with the wheel (Kirigami.WheelHandler sets
    contentY itself), it reached its top with the first row far below the
    header - a gap that stayed, and the rows at the top not made. At its
    top with the first row not right under the header, or above its
    origin, the view lays the rows out from the first again
    (positionViewAtBeginning) - once contentY has come to rest, not in
    the middle of the wheel's animation. Scrolled up and come to rest
    inside the header, it snaps to the top; down from it, it scrolls freely, and a jump
    to the first row (a tab, a key) stops at the header's foot, not inside
    it, and stays there.

    Only the header's own growth moves it: the list's origin also moves while
    a jump far down lays the rows out, before the view knows it left the top,
    and following that took a tab's jump in the category sections back to the
    top.
*/

import QtQuick

import org.kde.kirigami as Kirigami

QtObject {
    id: root

    required property Flickable view
    // The view's header (its headerItem, null for none): its growth is what
    // this follows.
    required property Item header

    // Whether the view shows its top, as of the last scroll: at originY,
    // or no further down than the header's foot - a header growing moves
    // contentY itself, before this hears of it, and a tab's rows coming
    // back with the row left the grid a part of the header down (QA
    // 2026-12-20). Measured from originY, a view far down whose origin
    // moved is not taken for one at its top.
    property bool atTop: true
    // Put at its top by pin(), to be there again at settle().
    property bool pinned: false
    // The last scroll went up (contentY fell).
    property bool _up: false
    property real _lastY: view ? view.contentY : 0
    // The view as the ListView or GridView it is (count, itemAtIndex,
    // positionViewAtBeginning): their common base is not a QML type.
    readonly property var _itemView: view

    // The view to its top, and kept there until settle().
    function pin() {
        pinned = true
        _toTop()
    }
    // The view laid out (the launcher opening): at its top if pinned.
    function settle() {
        if (pinned)
            _toTop()
        pinned = false
    }

    property Connections _view: Connections {
        target: root.view
        function onContentYChanged() {
            const y = root.view.contentY
            root._up = y < root._lastY
            root._lastY = y
            root.atTop = y - root.view.originY < (root.header ? root.header.height : 0) + 1
            if (root.atTop)
                root._rest.restart()
        }
        // A flick or a drag that came to rest in the header.
        function onMovementEnded() {
            if (root.atTop)
                Qt.callLater(root._settleFirstRow)
        }
    }
    // The wheel scrolls in steps Kirigami.WheelHandler animates, which set
    // contentY frame by frame without the view moving: a snap to the top
    // in between was undone by the next step - the view flickered at its
    // top and laid its rows out again and again. So the first row is
    // settled once contentY has come to rest.
    property Timer _rest: Timer {
        interval: Kirigami.Units.shortDuration
        onTriggered: if (root.atTop) root._settleFirstRow()
    }
    // The header grew or shrank: once the view has laid it out (originY
    // follows), back to the top if it was there.
    property Connections _header: Connections {
        target: root.header
        function onHeightChanged() {
            if (root.atTop) {
                // At once as well: the view has moved its origin in the same
                // layout, and the next frame comes before the deferred call.
                // The daemon's view gets its height as its window first
                // shows, and that layout grows the row: the first frame drew
                // the grid with the row half above it, the next moved it
                // down (contentY -48 at an origin of -182.5). Deferred too, for a view that moves its
                // origin only after the header told its height.
                root._toTop()
                Qt.callLater(root._toTop)
            }
        }
    }
    function _toTop() {
        if (root.view)
            root.view.contentY = root.view.originY
    }
    // At the top, the first row right under the header - or the rows laid
    // out from it again: also when the view went above its origin and the
    // first row is not even made yet, and when it came up into the header
    // (it snaps to the top). Not while a finger or a flick moves the view.
    function _settleFirstRow() {
        const v = root._itemView
        if (!v || v.count === 0 || v.moving)
            return
        const first = v.itemAtIndex(0)
        const headerFoot = root.header ? root.header.y + root.header.height : v.originY
        const displaced = v.contentY < v.originY - 1 || (first && Math.abs(first.y - headerFoot) > 1)
        const insideHeader = v.contentY > v.originY + 1 && v.contentY < headerFoot - 1
        if (displaced || (root._up && insideHeader))
            v.positionViewAtBeginning()
    }
}
