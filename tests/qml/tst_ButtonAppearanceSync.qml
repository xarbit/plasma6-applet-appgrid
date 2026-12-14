/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The panel button's icon and label, in both plasmoid variants: the applet
    holds a copy for the daemon's settings window, kept in step with its
    config, and the window's edits land in that config.
*/

import QtQuick
import QtTest

import "../../package/contents/ui/controllers"

TestCase {
    id: testCase
    name: "ButtonAppearanceSync"

    QtObject {
        id: configStub
        property string icon: "start-here-kde"
        property url customButtonImage: ""
        property bool useCustomButtonImage: false
        property string menuLabel: ""
    }

    QtObject {
        id: appletStub
        property var cached: ({})
        signal setButtonAppearanceRequested(var values)
        function updateButtonAppearanceCache(values) { cached = values }
    }

    Component {
        id: syncComponent
        ButtonAppearanceSync { applet: appletStub; configuration: configStub }
    }

    function test_theCopyFollowsAndEditsLand() {
        const sync = createTemporaryObject(syncComponent, testCase)
        verify(sync)
        compare(appletStub.cached.icon, "start-here-kde", "a copy from the start")
        configStub.menuLabel = "Apps"
        compare(appletStub.cached.menuLabel, "Apps", "the copy follows the config")
        appletStub.setButtonAppearanceRequested({ icon: "kde", menuLabel: "Start" })
        compare(configStub.icon, "kde")
        compare(configStub.menuLabel, "Start")
        compare(configStub.useCustomButtonImage, false, "a key not sent stays")
        compare(appletStub.cached.icon, "kde")
    }
}
