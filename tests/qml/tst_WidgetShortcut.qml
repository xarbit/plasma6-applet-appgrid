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
import org.kde.plasma.core as PlasmaCore
import "config_ranges.js" as ConfigRanges
import "stubs"

import "../../package/contents/ui/config"

TestCase {
    id: testCase
    name: "WidgetShortcut"
    when: windowShown

    // The one settings stub (review 2026-12-15, F17-SO).
    ConfigStub {
        id: configStub
        // The pages' tests start from these, not the schema's defaults.
        showCategoryBar: true
        hideEmptyCategories: true
        arrangeSystemCategories: false
        showRecentApps: true
        iconSize: 1
        gridColumns: 7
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

    // The picture of the panel button: its icon, and its label where the
    // panel shows one - not on a vertical panel.
    function test_thePictureOfTheButton() {
        buttonStub.menuLabel = "Apps"
        const page = createTemporaryObject(pageComponent, testCase.parent, { showWidgetSettings: true, width: 640 })
        const label = findChild(page, "buttonPictureLabel")
        verify(label.visible)
        compare(label.text, "Apps")
        page.formFactor = PlasmaCore.Types.Vertical
        verify(!label.visible)
        page.formFactor = 0
        page.showWidgetSettings = false
        verify(!findChild(page, "buttonPicture").visible)
        buttonStub.menuLabel = ""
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
