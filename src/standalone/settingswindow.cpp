/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "settingswindow.h"

#include "appgrid_debug.h"
#include "common/appgridfiles.h"

#include "appgridconfig.h"
#include "core/appgridcontroller.h"
#include "state/configsync.h"
#include "state/sharedsettings.h"

#include <KAboutData>
#include <KConfigGroup>
#include <KLocalizedQmlContext>
#include <KSharedConfig>
#include <KWindowConfig>

#include <QQmlApplicationEngine>
#include <QQuickWindow>

SettingsWindow::SettingsWindow(AppGridConfig *config, AppGridConfig *buffer, AppGridController *controller, std::function<void()> closed)
    : m_config(config)
    , m_buffer(buffer)
    , m_controller(controller)
    , m_closed(std::move(closed))
{
}

SettingsWindow::~SettingsWindow()
{
    // Destroyed before the QApplication, while the QQC2 style is still
    // alive: a clean window teardown. Null first: the delete hides the
    // window, and that says it closed.
    QQmlApplicationEngine *engine = m_engine;
    m_engine = nullptr;
    delete engine;
}

bool SettingsWindow::show()
{
    if (!m_engine) {
        load();
    }
    QQuickWindow *w = window();
    if (!w) {
        return false;
    }
    w->show();
    w->raise();
    w->requestActivate();
    return true;
}

namespace
{
KConfigGroup sizeGroup()
{
    return KSharedConfig::openStateConfig(AppGridFiles::state())->group(QStringLiteral("SettingsWindow"));
}
}

void SettingsWindow::restoreSize(QWindow *window)
{
    KWindowConfig::restoreWindowSize(window, sizeGroup());
}

void SettingsWindow::saveSize(const QWindow *window)
{
    KConfigGroup group = sizeGroup();
    KWindowConfig::saveWindowSize(window, group);
    ConfigSync::now(*group.config());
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
        // A QML error: the engine printed it. Say what it broke; show() says
        // so too, and the process ends with an error (review 2026-12-14,
        // D1-MI). In the app's category, as every other warning (review
        // 2026-12-14 second round, D7-GLM).
        qCWarning(APPGRID) << "the settings window failed to load (see the QML errors above)";
        delete m_engine;
        m_engine = nullptr;
        return;
    }
    restoreSize(window());
    QObject::connect(w, &QWindow::visibleChanged, m_engine, [this, w](bool visible) {
        if (!visible && m_engine) {
            saveSize(w);
            if (m_closed) {
                m_closed();
            }
        }
    });
}
