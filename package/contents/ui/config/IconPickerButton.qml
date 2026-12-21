/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The launcher button's icon picker as a SINGLE form control: a framed icon
    preview that opens the icon chooser (or accepts a dropped image file). Placed
    directly in the host's Kirigami.FormLayout (the host sets FormData.label), so
    it aligns with every other row — no nested FormLayout, which would render in a
    different wide/wrap mode and misalign (#191).

    Value-reading bindings depend on `revision` so a host can force a re-read of
    `configuration` after a revert / load-defaults.
*/

import QtQuick
import QtQuick.Controls as QQC2

import org.kde.iconthemes as KIconThemes
import org.kde.kirigami as Kirigami
import "../js/fileurl.js" as FileUrl

QQC2.Button {
    id: iconButton

    property var configuration
    property string defaultIcon: "dev.xarbit.appgrid"
    property int revision: 0

    // Whether a dropped @p url is an image file the button takes: a local
    // .png, .xpm, .svg or .svgz, the extension in any case - ".PNG" was
    // refused (review 2026-12-14 second round, F13-MI).
    function acceptsDrop(url) {
        const urlString = url.toString().toLowerCase()
        return urlString.startsWith("file:///")
            && [".png", ".xpm", ".svg", ".svgz"].some(ext => urlString.endsWith(ext))
    }
    // The configured icon: its theme name, or the dropped image's path.
    readonly property string iconText: {
        void iconButton.revision
        return (iconButton.configuration.useCustomButtonImage
            ? iconButton.configuration.customButtonImage : iconButton.configuration.icon) || ""
    }

    text: i18ndc("dev.xarbit.appgrid", "@action:button opens a menu to choose an icon", "Choose…")
    icon.name: iconText // a theme name, or a path
    // Not checkable: a press or the menu's close would write `checked` and
    // break this binding - the drag highlight stopped after the first press
    // (review 2026-12-13, F1-17).
    checked: dropHovered || iconMenu.opened
    onPressed: iconMenu.opened ? iconMenu.close() : iconMenu.open()
    Accessible.name: i18ndc("dev.xarbit.appgrid", "@action:button", "Choose icon")
    Accessible.description: QQC2.ToolTip.text

    QQC2.ToolTip.text: i18ndc("dev.xarbit.appgrid",
                              "@info:tooltip %1 is the icon-theme name or, if an image was dropped in, the file path of the configured launcher icon",
                              "Icon name is \"%1\"",
                              iconButton.iconText)
    QQC2.ToolTip.visible: iconButton.hovered
    QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay

    // An image file is over the button, or over the picture of the panel
    // button beside it (IconDropArea).
    property bool dropHovered: false
    function takeDrop(url) { iconDialog.setCustomButtonImage(FileUrl.localPath(url)) } // decoded: "My%20Icons" names nothing
    IconDropArea {
        anchors.fill: parent
        picker: iconButton
    }

    KIconThemes.IconDialog {
        id: iconDialog
        function setCustomButtonImage(image) {
            iconButton.configuration.customButtonImage = image || iconButton.configuration.icon || iconButton.defaultIcon
            iconButton.configuration.useCustomButtonImage = true;
        }
        onIconNameChanged: iconName => setCustomButtonImage(iconName)
    }

    QQC2.Menu {
        id: iconMenu
        y: parent.height

        QQC2.MenuItem {
            text: i18ndc("dev.xarbit.appgrid", "@item:inmenu Open icon chooser dialog", "Choose…")
            icon.name: "document-open-folder"
            onClicked: iconDialog.open()
        }
        QQC2.MenuItem {
            text: i18ndc("dev.xarbit.appgrid", "@item:inmenu Reset icon to default", "Clear Icon")
            icon.name: "edit-clear"
            onClicked: {
                iconButton.configuration.icon = iconButton.defaultIcon
                iconButton.configuration.customButtonImage = ""
                iconButton.configuration.useCustomButtonImage = false
            }
        }
    }
}
