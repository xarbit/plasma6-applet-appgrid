/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QObject>
#include <QTimer>

class QQuickWindow;

/**
 * The resident launcher's memory while nobody looks: once its window has been
 * hidden a while (MemoryTrim::AfterHideMs), what only drawing needs is let go -
 * the scene graph and the graphics context - QML's garbage is collected, and
 * the freed heap goes back to the system. Measured 2026-12-21: about 23 MB of
 * 156; the first frame after it takes some 40 ms longer. A quick reopen comes
 * before it and pays nothing.
 */
class HiddenWindowTrim : public QObject
{
    Q_OBJECT

public:
    /** Follows @p window, which owns it. */
    explicit HiddenWindowTrim(QQuickWindow *window);

    /** Let go of it now. */
    void trim();

private:
    QQuickWindow *const m_window;
    QTimer m_timer;
};
