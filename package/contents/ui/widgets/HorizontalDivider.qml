/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Themed horizontal separator line. Callers set width/visibility/opacity
    for their context; the line element itself is fixed here.

    The Plasma theme's line, as Plasma's own applets draw it, for the
    launcher's Plasma-themed surfaces. Not Kirigami.Separator, which follows
    the application colour scheme: the settings pages (Kirigami pages) use
    that one (review 2026-12-14 second round, F22-DS - not a rebuild of it).
*/

import QtQuick
import org.kde.ksvg as KSvg

Item {
    id: divider

    // The room it asks for; a layout rounds it up to one.
    implicitHeight: 0.5

    KSvg.SvgItem {
        width: parent.width
        height: 1
        imagePath: "widgets/line"
        elementId: "horizontal-line"
        // Drawn one pixel of the screen high, whatever its scale and
        // whatever height a layout rounds this item to: so high it covers
        // exactly one row wherever it lands. Half a logical pixel covered one
        // or two by chance at 150 %, and some lines looked twice as strong as
        // others (owner, 2026-12-21).
        transform: Scale { yScale: 1 / (divider.Window.window?.devicePixelRatio ?? 1) }
    }
}
