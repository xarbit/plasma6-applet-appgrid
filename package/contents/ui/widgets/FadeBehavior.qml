/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The one fade of the launcher (QA 2026-12-15: every animation from one
    place): `FadeBehavior on opacity {}` - a scroll arrow, the drill bar's
    spring cue, a scroll bar showing and going. Plasma's short duration, so
    it follows the user's speed and is instant with animations off.
*/

import QtQuick
import org.kde.kirigami as Kirigami

Behavior {
    NumberAnimation {
        duration: Kirigami.Units.shortDuration
    }
}
