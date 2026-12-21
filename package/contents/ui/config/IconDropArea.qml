/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Where an image file can be dropped to be the panel button's icon: hands
    it to the IconPickerButton.
*/

import QtQuick

import org.kde.draganddrop as DragDrop

DragDrop.DropArea {
    id: area

    // The IconPickerButton; it has one of these itself, so not by type.
    required property var picker

    onDragEnter: event => {
        picker.dropHovered = picker.acceptsDrop(event.mimeData.url)
        if (!picker.dropHovered)
            event.ignore()
    }
    onDragLeave: picker.dropHovered = false
    onDrop: event => {
        if (picker.dropHovered)
            picker.takeDrop(event.mimeData.url)
        picker.dropHovered = false
    }
}
