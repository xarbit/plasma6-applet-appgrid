/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Horizontal separator line. Callers set width/visibility/opacity for their
    context; the line itself is fixed here.

    Kirigami's, not the Plasma theme's line (KSvg): its colours are the Plasma
    theme's here, as every Kirigami.Theme colour in the launcher.
*/

import QtQuick
import org.kde.kirigami as Kirigami

Item {
    id: divider

    // The room it asks for; a layout rounds it up to one.
    implicitHeight: 0.5

    Kirigami.Separator {
        width: parent.width
        // One pixel of the screen, whatever its scale and whatever height a
        // layout rounds this item to: so high it covers exactly one row
        // wherever it lands. Half a logical pixel covered one or two by
        // chance at 150 %, and some lines looked twice as strong as others
        // (owner, 2026-12-21).
        height: 1 / (divider.Window.window?.devicePixelRatio ?? 1)
    }
}
