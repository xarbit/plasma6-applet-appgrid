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

import org.kde.ksvg as KSvg

KSvg.SvgItem {
    imagePath: "widgets/line"
    elementId: "horizontal-line"
    // Sub-pixel implicit height renders the line at half-alpha across a
    // single screen pixel. Softer than a full 1px line in any theme, and
    // consistent across separators regardless of each slot's fractional Y.
    implicitHeight: 0.5
}
