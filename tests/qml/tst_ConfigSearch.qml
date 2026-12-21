/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The Search page: each setting writes its key, and the preview's search
    shows it.
*/

import QtQuick
import QtTest
import org.kde.kirigami as Kirigami
import "stubs"

import "../../package/contents/ui/config"

TestCase {
    id: testCase
    name: "ConfigSearch"
    when: windowShown
    width: 700
    height: 900

    ConfigStub { id: configStub }
    function cleanup() { configStub.restore() }

    Component {
        id: pageComponent
        ConfigSearchContent { configuration: configStub; width: 680; height: 900 }
    }
    function make() {
        const page = createTemporaryObject(pageComponent, testCase.parent)
        verify(page)
        return page
    }

    function test_theBoxesWriteTheirKeys_data() {
        return ["searchInlineCompletion", "showSearchShortcuts", "searchUsesFrecency", "searchShowsHidden", "searchAll", "searchShowIcons", "searchShowActions"].map(key => ({ tag: key }))
    }
    function test_theBoxesWriteTheirKeys(data) {
        const box = findChild(make(), data.tag)
        verify(box)
        configStub[data.tag] = false
        verify(!box.checked)
        mouseClick(box)
        compare(configStub[data.tag], true)
        configStub[data.tag] = false
        verify(!box.checked)
    }

    function test_howAppsAreDescribed() {
        const page = make()
        const byType = findChild(page, "describeByType")
        const byDescription = findChild(page, "describeByDescription")
        verify(byDescription.checked && !byType.checked)
        const about = findChild(page, "previewAbout0")
        const described = about.text
        byType.click()
        compare(configStub.searchDescribesByGenericName, true)
        verify(byType.checked && !byDescription.checked)
        verify(about.text !== described)
        byDescription.click()
        compare(configStub.searchDescribesByGenericName, false)
        compare(about.text, described)
    }

    function test_thePreviewShowsIt() {
        const page = make()
        const preview = findChild(page, "searchPreview")
        const names = () => preview.results.map(result => result.name)
        compare(names(), ["Konsole", "Kontact"])
        // Often used first - from the usage history.
        configStub.searchUsesFrecency = true
        compare(names(), ["Kontact", "Konsole"])
        configStub.enableUsageHistory = false
        compare(names(), ["Konsole", "Kontact"])
        configStub.searchShowsHidden = true
        compare(names()[2], "Konqueror")
        configStub.useExtraRunners = true
        compare(names().length, 4)
        const completion = findChild(preview, "previewCompletion")
        verify(!completion.visible)
        configStub.searchInlineCompletion = true
        verify(completion.visible)
        compare(completion.text, "sole")
        verify(!findChild(preview, "previewNumber0").visible)
        configStub.showSearchShortcuts = true
        const number = findChild(preview, "previewNumber0")
        verify(number.visible)
        // As in the launcher: the number, the icon, the text, the buttons.
        const icon = findChild(preview, "previewIcon0")
        const actions = findChild(preview, "previewActions0")
        tryVerify(() => number.x < icon.x && icon.x < actions.x)
        configStub.searchShowIcons = false
        verify(!icon.visible)
        configStub.searchShowActions = false
        verify(!actions.visible)
    }

    // The search field's own text.
    function test_thePlaceholderText() {
        const page = make()
        findChild(page, "searchPlaceholder").text = "Find it"
        compare(configStub.searchPlaceholder, "Find it")
    }

    // As large as in the launcher.
    function test_thePreviewsIconSize() {
        const page = make()
        const icon = findChild(page, "previewIcon0")
        configStub.iconSize = 2
        const large = icon.width
        compare(large, Kirigami.Units.iconSizes.huge)
        configStub.iconSize = 0
        tryVerify(() => icon.width < large)
    }
}
