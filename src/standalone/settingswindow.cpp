/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "settingswindow.h"

#include "appgrid_debug.h"
#include "common/appgridfiles.h"
#include "common/memorytrim.h"

#include "appgridconfig.h"
#include "core/appgridcontroller.h"
#include "state/sharedsettings.h"

#include <KAboutData>
#include <KLocalizedQmlContext>

#include <QQmlApplicationEngine>
#include <QQuickWindow>

SettingsWindow::SettingsWindow(AppGridConfig *config, AppGridConfig *buffer, AppGridController *controller)
    : m_config(config)
    , m_buffer(buffer)
    , m_controller(controller)
{
    m_trimAfterClose.setSingleShot(true);
    m_trimAfterClose.setInterval(MemoryTrim::AfterHideMs);
    QObject::connect(&m_trimAfterClose, &QTimer::timeout, &MemoryTrim::now);
}

SettingsWindow::~SettingsWindow()
{
    // Declared after the QApplication in main(), so destroyed before it while
    // the QQC2 style is still alive — a clean window teardown. Null first: the
    // delete hides the window, re-entering destroy() via visibleChanged.
    QQmlApplicationEngine *engine = m_engine;
    m_engine = nullptr;
    delete engine;
}

void SettingsWindow::show()
{
    m_trimAfterClose.stop();
    if (!m_engine) {
        load();
    }
    if (QQuickWindow *w = window()) {
        w->show();
        w->raise();
        w->requestActivate();
    }
}

QQuickWindow *SettingsWindow::window() const
{
    if (!m_engine) {
        return nullptr;
    }
    const QList<QObject *> roots = m_engine->rootObjects();
    return roots.isEmpty() ? nullptr : qobject_cast<QQuickWindow *>(roots.first());
}

QStringList SettingsWindow::editableKeys() const
{
    const QStringList buttonKeys = AppGridFiles::buttonKeys();
    QStringList keys;
    const auto items = m_buffer->items();
    for (const KConfigSkeletonItem *item : items) {
        if (!buttonKeys.contains(item->name())) {
            keys.append(item->name());
        }
    }
    return keys;
}

void SettingsWindow::load()
{
    m_engine = new QQmlApplicationEngine;
    // Sets the localized context as the root context object (and honours
    // the TRANSLATION_DOMAIN macro, which the standalone target defines).
    KLocalization::setupLocalizedContext(m_engine);
    // Fail-loud contract: ConfigWindow.qml declares these `required`, so a
    // missing injection errors at load instead of silently undefined (#6).
    m_engine->setInitialProperties({
        {QStringLiteral("appGridConfig"), QVariant::fromValue(m_config)},
        {QStringLiteral("appGridConfigBuffer"), QVariant::fromValue(m_buffer)},
        {QStringLiteral("appGridController"), QVariant::fromValue(m_controller)},
        {QStringLiteral("aboutData"), QVariant::fromValue(KAboutData::applicationData())},
        {QStringLiteral("editableKeys"), editableKeys()},
        {QStringLiteral("widgetKeys"), AppGridFiles::widgetKeys()},
        {QStringLiteral("configRanges"), SharedSettings::ranges(*m_buffer)},
    });
    m_engine->load(QUrl(QStringLiteral("qrc:/qt/qml/appgrid/ConfigWindow.qml")));
    const QQuickWindow *w = window();
    if (!w) {
        // A QML error: the engine printed it. Say what it broke, and drop the
        // engine, so the next "Configure" tries again instead of showing
        // nothing for the rest of the session (review 2026-12-14, D1-MI).
        // In the app's category, as every other warning (review 2026-12-14
        // second round, D7-GLM).
        qCWarning(APPGRID) << "the settings window failed to load (see the QML errors above)";
        delete m_engine;
        m_engine = nullptr;
        return;
    }
    QObject::connect(w, &QWindow::visibleChanged, m_engine, [this](bool visible) {
        if (!visible) {
            destroy();
        }
    });
}

void SettingsWindow::destroy()
{
    if (!m_engine) {
        return;
    }
    // Gone, its memory goes back to the system: the window's engine, its
    // pages and their icons are the settings' whole footprint (MemoryTrim).
    // Not at once: the last of it is let go only after the engine, and
    // trimmed that early 15 MB of it stayed (measured 2026-12-21).
    m_trimAfterClose.start();
    m_engine->deleteLater();
    m_engine = nullptr;
}
