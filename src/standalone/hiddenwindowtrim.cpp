/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "standalone/hiddenwindowtrim.h"

#include "common/memorytrim.h"

#include <QQmlEngine>
#include <QQuickWindow>

HiddenWindowTrim::HiddenWindowTrim(QQuickWindow *window)
    : QObject(window)
    , m_window(window)
{
    m_timer.setSingleShot(true);
    m_timer.setInterval(MemoryTrim::AfterHideMs);
    connect(&m_timer, &QTimer::timeout, this, &HiddenWindowTrim::trim);
    connect(window, &QWindow::visibleChanged, this, [this](bool visible) {
        if (visible) {
            m_timer.stop();
        } else {
            m_timer.start();
        }
    });
}

void HiddenWindowTrim::trim()
{
    if (m_window->isVisible()) {
        return;
    }
    // Persistent again at once: not persistent, Qt would let go at every
    // hide, and a quick reopen would pay for it.
    m_window->setPersistentSceneGraph(false);
    m_window->setPersistentGraphics(false);
    m_window->releaseResources();
    m_window->setPersistentSceneGraph(true);
    m_window->setPersistentGraphics(true);
    if (QQmlEngine *engine = qmlEngine(m_window)) {
        engine->collectGarbage();
    }
    MemoryTrim::now();
}
