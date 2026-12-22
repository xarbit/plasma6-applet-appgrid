/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QStringList>

#include <functional>

class AppGridConfig;
class AppGridController;
class QQmlApplicationEngine;
class QQuickWindow;
class QWindow;

/**
 * The settings window, in its own QQmlApplicationEngine using the desktop
 * colour platform (unlike the launcher's Plasma theme), in a process of its
 * own (SettingsProcess). Closed, it says so, and the process ends.
 */
class SettingsWindow
{
public:
    SettingsWindow(AppGridConfig *config, AppGridConfig *buffer, AppGridController *controller, std::function<void()> closed);
    ~SettingsWindow();

    SettingsWindow(const SettingsWindow &) = delete;
    SettingsWindow &operator=(const SettingsWindow &) = delete;

    /** Shown and raised; false when its QML failed to load (the engine
     *  printed why). */
    bool show();

    /** The size it had when last closed, kept with what use leaves behind
     *  (appgridstaterc), as KDE's windows keep theirs (KWindowConfig). */
    static void restoreSize(QWindow *window);
    static void saveSize(const QWindow *window);

private:
    [[nodiscard]] QQuickWindow *window() const;
    // Every setting of the shared schema the window buffers for Apply/Cancel:
    // all of them but the panel button's appearance, which the plasmoid
    // owns (#191). Read from the generated config, so a new setting is
    // buffered without being listed anywhere.
    [[nodiscard]] QStringList editableKeys() const;
    void load();

    AppGridConfig *const m_config;
    AppGridConfig *const m_buffer;
    AppGridController *const m_controller;
    const std::function<void()> m_closed;
    QQmlApplicationEngine *m_engine = nullptr;
};
