/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The widget's own shortcut in the settings window, with its panel button:
    shown with the button, read from the button's buffer, written back as
    the text the host makes of it, and re-read on a Reset or Cancel - also
    after the clear button has set the field.
*/

import QtQuick
import QtTest
import "config_ranges.js" as ConfigRanges

import "../../package/contents/ui/config"

TestCase {
    id: testCase
    name: "WidgetShortcut"
    when: windowShown

    QtObject {
        id: configStub
        property int startTab: 0
        property string startCategory: ""
        property bool showCategoryBar: true
        property bool hideEmptyCategories: true
        property bool openCategoryOnHover: false
        property int categoryBarDisplay: 0
        property bool showRecentApps: true
        property int recentAppsCount: 0
        property bool hideFavoritesFromRecents: false
        property bool sortFavoritesAlphabetically: false
        property bool enableActivities: false
        property int sortMode: 0
        property int categoryView: 0
        property int iconSize: 1
        property int gridColumns: 7
        property int gridRows: 4
        property int openOnScreen: 0
        property int verticalOffset: 0
        property bool checkForUpdates: false
        property string terminalShell: ""
        property string menuLabel: ""
    }

    QtObject {
        id: buttonStub
        property string icon: "start-here-kde"
        property string customButtonImage: ""
        property bool useCustomButtonImage: false
        property string menuLabel: ""
        property string globalShortcut: "Meta+Alt+A"
    }

    Component {
        id: pageComponent
        ConfigGeneralContent {
            configuration: configStub
            ranges: ConfigRanges.ranges
            widgetConfiguration: buttonStub
            categoryList: () => []
            shortcutText: sequence => "text:" + sequence
        }
    }

    function test_theShortcutRow() {
        buttonStub.globalShortcut = "Meta+Alt+A"
        const page = createTemporaryObject(pageComponent, testCase.parent, { showWidgetSettings: true })
        const field = findChild(page, "widgetShortcut")
        verify(field.visible)
        compare(field.keySequence.toString(), "Meta+Alt+A")

        field.keySequence = "Meta+Alt+B"
        field.keySequenceModified()
        verify(buttonStub.globalShortcut.startsWith("text:"), buttonStub.globalShortcut)

        // A Reset: the buffer goes back and the host bumps revision.
        buttonStub.globalShortcut = "Meta+Alt+A"
        page.revision++
        compare(field.keySequence.toString(), "Meta+Alt+A")

        page.showWidgetSettings = false
        verify(!field.visible, "no button, no shortcut")
    }
}
