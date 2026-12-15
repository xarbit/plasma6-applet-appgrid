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

    Only the header's own growth moves it: the list's origin also moves while
    a jump far down lays the rows out, before the view knows it left the top,
    and following that took a tab's jump in the category sections back to the
    top (QA 2026-12-15).
*/

import QtQuick

QtObject {
    id: root

    required property Flickable view
    // The view's header (its headerItem, null for none): its growth is what
    // this follows.
    required property Item header

    // Whether the view shows its top, as of the last scroll.
    property bool atTop: true

    property Connections _view: Connections {
        target: root.view
        function onContentYChanged() {
            root.atTop = Math.abs(root.view.contentY - root.view.originY) < 1
        }
    }
    // The header grew or shrank: once the view has laid it out (originY
    // follows), back to the top if it was there.
    property Connections _header: Connections {
        target: root.header
        function onHeightChanged() {
            if (root.atTop)
                Qt.callLater(root._toTop)
        }
    }
    function _toTop() {
        if (root.view)
            root.view.contentY = root.view.originY
    }
}
