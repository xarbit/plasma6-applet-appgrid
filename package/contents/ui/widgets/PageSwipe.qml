/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    A sideways swipe between pages: a finger on the touchscreen, or two on
    the touchpad (a sideways scroll). Toward the reading direction's end
    edge - left to right, right to left in a right-to-left language - goes
    back (out of a folder, or to the tab before); the other way forward (the
    tab after). Either way only where there is somewhere to go (canGoBack,
    canGoForward): the content follows (bind it: `transform: Translate { x:
    swipe.offset }`) and, let go past commitFraction of the width (a fifth)
    or with a flick, slides out and the page changes; short of that, or
    with nowhere to go, it springs back.

    Placed under the content, over the same area: the grid scrolls up and
    down and keeps its vertical swipes and taps; only a sideways movement
    reaches this. The touchpad comes through the grid's wheel handler
    (takeWheel). A tile is picked up by a long press
    (CellGestures), never by a swipe, so a swipe moves no icon.
*/

import QtQuick
import org.kde.kirigami as Kirigami

import "../js/constants.js" as Const

Item {
    id: swipe

    // There is a page to go back to (a folder level, the tab before), or
    // forward to (the tab after).
    property bool canGoBack: false
    property bool canGoForward: false
    readonly property bool active: canGoBack || canGoForward
    // A right-to-left layout: "back" is the other way.
    // Qt.application.layoutDirection exists (QQuickApplication); qmllint does not know it.
    property bool mirrored: Qt.application.layoutDirection === Qt.RightToLeft // qmllint disable missing-property

    // How far the content has followed, in pixels, positive toward "back" -
    // or, after the page changed, from where the new one comes in.
    readonly property real offset: _offset
    // The same as a share of the width, 0..1: for the content's fade and
    // shrink, so the swipe reads as the page being taken away.
    readonly property real progress: width > 0 ? Math.min(1, Math.abs(_offset) / width) : 0

    // Past this share of the width, a let-go goes back.
    property real commitFraction: 1 / 5
    // A flick this fast (px/s) goes back however short.
    property real flickVelocity: 600

    signal backRequested()
    signal forwardRequested()

    property real _offset: 0
    readonly property int _dir: mirrored ? -1 : 1
    // The touchpad's scroll, summed over a gesture.
    property real _wheelSum: 0

    // Follow @p dx (positive: toward "back" in a left-to-right layout), only
    // a way there is a page, never past the width.
    function _follow(dx) {
        if (!active || _settle.running || _enter.running)
            return
        const toBack = dx * _dir
        _offset = _dir * Math.max(canGoForward ? -width : 0, Math.min(canGoBack ? width : 0, toBack))
    }

    // The gesture ended: change the page, or spring back.
    function _finish(velocity) {
        if (_offset === 0)
            return
        // +1: toward back, -1: toward forward.
        const way = _offset * _dir > 0 ? 1 : -1
        const far = Math.abs(_offset) > width * commitFraction
        const fast = velocity * _dir * way > flickVelocity
        _settle.commit = far || fast
        _settle.to = _settle.commit ? way * _dir * width : 0
        _settle.restart()
    }

    // The new page comes in from the side the gesture came from, the way
    // the one left went out: @p back true after going back. The panel
    // calls it on a page that another view shows.
    function enterAfter(back) {
        _settle.stop()
        _offset = (back ? -1 : 1) * _dir * width * 0.3
        _enter.restart()
    }

    NumberAnimation {
        id: _settle
        property bool commit: false
        target: swipe
        property: "_offset"
        duration: Math.round(250 * Const.animationScale(Kirigami.Units.longDuration))
        easing.type: Easing.OutCubic
        onFinished: {
            if (commit) {
                const back = swipe._offset * swipe._dir > 0
                if (back)
                    swipe.backRequested()
                else
                    swipe.forwardRequested()
                swipe.enterAfter(back)
            }
        }
    }
    NumberAnimation {
        id: _enter
        target: swipe
        property: "_offset"
        to: 0
        duration: Math.round(250 * Const.animationScale(Kirigami.Units.longDuration))
        easing.type: Easing.OutCubic
    }

    // A finger: a sideways drag. The grid takes up-and-down ones first.
    DragHandler {
        id: touch
        target: null
        enabled: swipe.active
        acceptedDevices: PointerDevice.TouchScreen
        // From the grid's flick, not from a picked-up tile's drag
        // (CellGestures): an icon being moved stays moved.
        grabPermissions: PointerHandler.CanTakeOverFromItems
        xAxis.enabled: true
        yAxis.enabled: false
        onActiveTranslationChanged: swipe._follow(activeTranslation.x)
        onActiveChanged: {
            if (!active)
                swipe._finish(centroid.velocity.x)
        }
    }

    // The touchpad (or a tilt wheel): a sideways scroll, summed until it
    // rests. Fed by the grid's Kirigami.WheelHandler, which scrolls the grid
    // otherwise and so sees every wheel event first: its onWheel calls this
    // and blocks its own scrolling when it returns true. An up-and-down
    // scroll is the grid's and returns false.
    function takeWheel(pixelDelta, angleDelta) {
        if (!active)
            return false
        const dx = pixelDelta.x !== 0 ? pixelDelta.x : angleDelta.x / 2
        const dy = pixelDelta.y !== 0 ? pixelDelta.y : angleDelta.y / 2
        // A swipe under way keeps every scroll until it rests: a touchpad
        // swipe is never quite level, and a steeper event let the grid
        // scroll and the swipe stall - past the rest, spring back - mid-way
        // (QA 2026-12-14, QA5). Only its start must be sideways.
        const going = _wheelRest.running
        if (!going && Math.abs(dx) <= Math.abs(dy))
            return false
        // The fingers lifting: the touchpad's last scroll moves nothing.
        // Settle now, not after the rest's pause (QA5).
        if (going && dx === 0 && dy === 0) {
            _wheelRest.stop()
            _wheelRest.triggered()
            return true
        }
        _wheelSum += dx
        _follow(_wheelSum)
        _wheelRest.restart()
        return true
    }
    Timer {
        id: _wheelRest
        interval: 150
        onTriggered: {
            swipe._wheelSum = 0
            swipe._finish(0)
        }
    }
}
