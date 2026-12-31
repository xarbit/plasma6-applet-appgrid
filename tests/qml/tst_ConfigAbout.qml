/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The About page: what KAboutData says, the system for a bug report, and
    that AppGrid is not KDE's.
*/

import QtQuick
import QtTest

import "../../package/contents/ui/config"

TestCase {
    id: testCase
    name: "ConfigAbout"
    when: windowShown
    width: 640
    height: 900

    readonly property var about: ({
        displayName: "AppGrid", version: "2.0.0", shortDescription: "A launcher", copyrightStatement: "© AppGrid Contributors",
        desktopFileName: "dev.xarbit.appgrid", homepage: "https://example.org", bugAddress: "https://example.org/bugs",
        licenses: [{ name: "GPL v2", text: "The text of it" }],
        authors: [{ name: "Ann", task: "", webAddress: "" }],
        credits: [{ name: "Bo", task: "Code", webAddress: "https://example.org/bo" }, { name: "<b>Cy</b>", task: "Testing", webAddress: "" }]
    })

    Component {
        id: pageComponent
        ConfigAboutContent {
            width: 620
            aboutData: testCase.about
            systemInfo: ({ appgridVersion: "2.0.0-dev", plasmaVersion: "6.8.4", os: "" })
        }
    }
    SignalSpy { id: copied; signalName: "copyRequested" }
    SignalSpy { id: opened; signalName: "openRequested" }

    // Its pages open through the host (KIO, as every other open), not
    // past it with plain Qt.
    function test_thePagesOpenThroughTheHost() {
        const page = createTemporaryObject(pageComponent, testCase.parent)
        opened.target = page
        opened.clear()
        findChild(page, "aboutWebsite").clicked()
        findChild(page, "aboutReportBug").clicked()
        compare(opened.count, 2)
        compare(opened.signalArguments[0][0].toString(), "https://example.org")
        compare(opened.signalArguments[1][0].toString(), "https://example.org/bugs")
    }

    function test_thePage() {
        const page = createTemporaryObject(pageComponent, testCase.parent)
        verify(page)
        compare(findChild(page, "aboutVersion").text, "2.0.0")
        const credits = findChild(page, "aboutCredits")
        compare(findChild(credits, "personName0").text, "Bo")
        const second = findChild(credits, "personName1")
        compare(second.text, "<b>Cy</b>")
        compare(second.textFormat, Text.PlainText)
        // One below the other.
        tryVerify(() => second.mapToItem(credits, 0, 0).y > findChild(credits, "personName0").mapToItem(credits, 0, 0).y)
        verify(findChild(page, "aboutNotKde").text.includes("unofficial project. It is not made, supported or endorsed by KDE"))
        copied.target = page
        findChild(page, "copySystemInfo").clicked()
        compare(copied.count, 1)
    }

    function test_theLicense() {
        const page = createTemporaryObject(pageComponent, testCase.parent)
        const dialog = findChild(page, "licenseDialog")
        findChild(page, "aboutLicense").clicked()
        tryCompare(dialog, "opened", true)
        compare(dialog.title, "GPL v2")
        dialog.close()
    }
}
