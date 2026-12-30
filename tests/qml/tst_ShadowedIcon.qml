/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    ShadowedIcon: the crisp icon draws on top of its shadow; grown (the Grow
    hover), it is drawn larger, not scaled. The shadow's own look:
    test_iconshadow.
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

    // Another app's icon shows at once: no fade, which left cells and rows
    // that show another app blank for a moment.
    function test_anotherIconShowsWithoutAFade() {
        var icon = createTemporaryObject(iconComponent, stage, { shadowEnabled: false })
        var crisp = findChild(icon, "crispIcon")
        compare(crisp.animated, false)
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
}
