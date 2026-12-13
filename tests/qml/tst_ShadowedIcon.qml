/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    ShadowedIcon: with the shadow on, the crisp icon draws on top of the
    MultiEffect; grown (the Grow hover), it is drawn larger, not scaled. The effect's output is not aligned to device pixels, so at
    a fractional scale its copy of the icon is soft; the icon above it must
    stay visible, or every grid icon goes soft (measured on a GPU at scale
    1.5 and 1.75; the offscreen test renderer draws no effects at all).
*/

import QtQuick
import QtQuick.Window
import QtTest

import "../../package/contents/ui/widgets"
import "../../package/contents/ui/iconanims"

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
        id: growComponent
        GrowAnim {}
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

    // Grown, the icon is drawn at the larger size, not scaled: a scaled icon
    // is its small texture stretched, soft on hover (#227).
    function test_growDrawsTheIconLarger() {
        var icon = createTemporaryObject(iconComponent, stage, { shadowEnabled: false })
        var crisp = findChild(icon, "crispIcon")
        icon.grow = 1.25
        compare(crisp.width, 60)
        compare(crisp.height, 60)
        compare(crisp.scale, 1)
        compare(crisp.roundToIconSize, false)
        icon.grow = 1.0
        compare(crisp.width, 48)
        compare(crisp.roundToIconSize, true)
    }

    function test_growHoverGrowsWithoutScaling() {
        var icon = createTemporaryObject(iconComponent, stage, { shadowEnabled: true })
        var anim = createTemporaryObject(growComponent, stage, { target: icon })
        anim.hovered = true
        tryCompare(icon, "grow", 1.3, 2000)
        compare(icon.scale, 1)
        anim.hovered = false
        tryCompare(icon, "grow", 1.0, 2000)
        compare(icon.scale, 1)
    }
}
