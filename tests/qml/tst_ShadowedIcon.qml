/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    ShadowedIcon: with the shadow on, the crisp icon draws on top of the
    MultiEffect. The effect's output is not aligned to device pixels, so at
    a fractional scale its copy of the icon is soft; the icon above it must
    stay visible, or every grid icon goes soft (measured on a GPU at scale
    1.5 and 1.75; the offscreen test renderer draws no effects at all).
*/

import QtQuick
import QtQuick.Window
import QtTest

import "../../package/contents/ui/widgets"

TestCase {
    id: testCase
    name: "ShadowedIcon"
    when: windowShown

    // TestCase itself is not visible: give the icon a window of its own,
    // so its children's visibility means what it does on screen.
    Window {
        width: 100
        height: 100
        visible: true
        Item {
            id: stage
            anchors.fill: parent
        }
    }

    Component {
        id: iconComponent
        ShadowedIcon {
            width: 48
            height: 48
            source: "user-trash"
        }
    }

    function test_crispIconDrawsAboveTheShadow_data() {
        return [ { tag: "shadow", shadow: true }, { tag: "no shadow", shadow: false } ]
    }

    function test_crispIconDrawsAboveTheShadow(data) {
        var icon = createTemporaryObject(iconComponent, stage, { shadowEnabled: data.shadow })
        var crisp = findChild(icon, "crispIcon")
        var shadow = findChild(icon, "shadowPass")
        verify(crisp !== null && shadow !== null)
        tryVerify(function() { return !data.shadow || shadow.status === Loader.Ready }, 3000)
        verify(crisp.visible)
        verify(crisp.z > shadow.z)
        compare(shadow.active, data.shadow)
    }
}
