/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    A settings page with a preview of what it sets (owner, 2026-12-21). At
    the top the preview has its full height; scrolled, it gets smaller and
    stays there, so that a change further down is seen as it is made. The
    page scrolls itself: hosts give it their room, no scroll view.
*/

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

import org.kde.kirigami as Kirigami

Item {
    id: page

    default property alias content: column.data
    // Its implicitHeight is its full height at the width it is given; it draws
    // itself in the height it gets, and takes no input.
    required property Item preview
    // The least height it needs while the page is scrolled.
    required property real compactHeight
    // The page's own width is the window's; its settings keep to this.
    property real maximumWidth: Kirigami.Units.gridUnit * 36

    readonly property real _margin: Kirigami.Units.largeSpacing
    readonly property real _titleHeight: title.implicitHeight + _margin
    readonly property real _full: _titleHeight + preview.implicitHeight + _margin
    // Never most of the page, however small the window.
    readonly property real _compact: Math.min(compactHeight, height * 0.45) + 2 * _margin
    readonly property real _scrolled: Math.max(0, flickable.contentY)
    // What covers the top of the page now.
    readonly property real pinnedHeight: Math.max(Math.min(_compact, _full), _full - _scrolled)

    function _scrollTo(y) {
        flickable.contentY = Math.max(0, Math.min(flickable.contentHeight - flickable.height, y))
    }
    // A control reached by Tab comes out from under the preview, or up from
    // below. Not one that is clicked: moved between press and release, the
    // click was lost (review 2026-12-21).
    function _reveal(item) {
        let inside = item
        let reason = undefined
        while (inside && inside !== column) {
            // A spin box's own field has no reason; the box has.
            reason = reason ?? inside.focusReason
            inside = inside.parent
        }
        if (!inside || reason === Qt.MouseFocusReason)
            return
        const top = item.mapToItem(column, 0, 0).y + column.y
        if (top - _compact - _margin < _scrolled && top - _margin < _scrolled + pinnedHeight)
            _scrollTo(top - _compact - _margin)
        else if (top + item.height + _margin > _scrolled + flickable.height)
            _scrollTo(top + item.height + _margin - flickable.height)
    }
    Connections {
        target: page.Window.window
        function onActiveFocusItemChanged() {
            const item = page.Window.activeFocusItem
            if (item)
                page._reveal(item)
        }
    }

    QQC2.ScrollView {
        id: scroll
        anchors.fill: parent
        contentWidth: availableWidth
        // Never sideways - its bar, unseen, took the clicks at the bottom.
        QQC2.ScrollBar.horizontal.policy: QQC2.ScrollBar.AlwaysOff

        Flickable {
            id: flickable
            objectName: "pageFlickable"
            contentHeight: column.y + column.implicitHeight + page._margin
            boundsBehavior: Flickable.StopAtBounds
            clip: true

            ColumnLayout {
                id: column
                y: page._full
                x: (flickable.width - width) / 2
                // From the view's own width, the scroll bar's room taken
                // whether it shows or not: from the flickable's, which the
                // bar narrows as the content outgrows the page, the width
                // moved the height (the preview scales with it), the height
                // the bar, and the bar the width - a binding loop each time
                // a page with a preview opened (review 2026-12-22).
                width: Math.min(scroll.width - scroll.QQC2.ScrollBar.vertical.width - 2 * page._margin, page.maximumWidth)
                spacing: Kirigami.Units.largeSpacing
            }
        }
    }

    Rectangle {
        objectName: "pinnedPreview"
        x: flickable.x // beside the scroll bar, on either side
        width: flickable.width
        height: page.pinnedHeight
        color: Kirigami.Theme.backgroundColor
        clip: true

        SectionTitle {
            id: title
            x: column.x
            y: -page._scrolled
            width: column.width
            text: i18ndc("dev.xarbit.appgrid", "@title:group", "Preview")
            iconName: "view-visible-symbolic"
        }
        Item {
            x: column.x
            y: Math.max(page._margin, page._titleHeight - page._scrolled)
            width: column.width
            height: page.pinnedHeight - page._margin - y
            children: [page.preview]
        }
        // Over all of it: nothing in it or under it is pressed. The wheel
        // and a finger scroll the page.
        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.AllButtons
            hoverEnabled: true
            onWheel: wheel => wheel.accepted = false
        }
        DragHandler {
            property real from: 0
            target: null
            acceptedDevices: PointerDevice.TouchScreen
            xAxis.enabled: false
            onActiveChanged: from = flickable.contentY
            onActiveTranslationChanged: {
                if (active)
                    page._scrollTo(from - activeTranslation.y)
            }
        }
        Kirigami.Separator {
            visible: page._scrolled > 0
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        }
    }
}
