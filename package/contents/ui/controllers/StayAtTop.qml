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
*/

import QtQuick

QtObject {
    id: root

    required property Flickable view

    // Whether the view shows its top, as of the last scroll.
    property bool atTop: true

    property Connections _view: Connections {
        target: root.view
        function onContentYChanged() {
            root.atTop = Math.abs(root.view.contentY - root.view.originY) < 1
        }
        function onOriginYChanged() {
            if (root.atTop)
                root.view.contentY = root.view.originY
        }
    }
}
