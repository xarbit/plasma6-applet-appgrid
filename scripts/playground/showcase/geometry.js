// SPDX-FileCopyrightText: 2026 AppGrid Contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Where each window is on the screen, for showcase/session.sh: a Wayland
// program cannot know its own place, KWin does. Printed to KWin's log.
for (const window of workspace.stackingOrder) {
    const g = window.clientGeometry;
    print("SHOWCASE " + window.resourceClass + "\t" + g.x + "\t" + g.y + "\t" + g.width + "\t" + g.height + "\t" + window.caption);
}
