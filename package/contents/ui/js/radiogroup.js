/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The arrow keys in a group of buttons one of which is chosen (the settings'
    PictureChoice and ButtonChoice), as in a group of radio buttons: to the
    neighbour, which is chosen with it.
*/
.pragma library

// The button @p event leads to from @p at of @p buttons, or undefined; it is
// accepted where it is an arrow. @p mirrored: right to left.
function neighbour(event, buttons, at, mirrored) {
    const sideways = event.key === Qt.Key_Left || event.key === Qt.Key_Right
    const step = event.key === Qt.Key_Right || event.key === Qt.Key_Down ? 1 : event.key === Qt.Key_Left || event.key === Qt.Key_Up ? -1 : 0
    if (step === 0)
        return undefined
    event.accepted = true
    return buttons[at + (mirrored && sideways ? -step : step)]
}
