/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The icon picker takes a dropped local image file: .png, .xpm, .svg or
    .svgz, in any case (review 2026-12-14 second round, F13-MI: ".PNG" was
    refused), and nothing else.
*/

import QtQuick
import QtTest

TestCase {
    name: "IconPickerButton"

    QtObject {
        id: config
        property string icon: ""
        property bool useCustomButtonImage: false
        property string customButtonImage: ""
    }

    function test_acceptsImagesInAnyCase_data() {
        return [
            { tag: "png", url: "file:///home/u/a.png", taken: true },
            { tag: "PNG", url: "file:///home/u/a.PNG", taken: true },
            { tag: "Svgz", url: "file:///home/u/a.Svgz", taken: true },
            { tag: "xpm", url: "file:///home/u/a.xpm", taken: true },
            { tag: "jpg", url: "file:///home/u/a.jpg", taken: false },
            { tag: "remote", url: "https://example.org/a.png", taken: false },
        ]
    }
    function test_acceptsImagesInAnyCase(data) {
        const c = Qt.createComponent("../../package/contents/ui/config/IconPickerButton.qml")
        verify(c.status === Component.Ready, c.errorString())
        const button = createTemporaryObject(c, this, { configuration: config })
        verify(button)
        compare(button.acceptsDrop(data.url), data.taken)
    }
}
