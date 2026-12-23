// SPDX-FileCopyrightText: 2026 AppGrid Contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The settings window in the middle of the screen, for showcase/session.sh:
// after its size changes, KWin keeps its top left corner where it was.
for (const window of workspace.stackingOrder) {
    if (window.resourceClass.indexOf("appgrid") >= 0 && window.caption.indexOf("Settings") >= 0) {
        const area = workspace.clientArea(KWin.PlacementArea, window);
        const g = window.frameGeometry;
        window.frameGeometry = { x: Math.round(area.x + (area.width - g.width) / 2), y: Math.round(area.y + (area.height - g.height) / 2),
                                 width: g.width, height: g.height };
    }
}
