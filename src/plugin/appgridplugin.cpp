/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "plugin/appgridplugin.h"
#include "common/appgridfiles.h"
#include "state/widgetsettings.h"
#include "system/plasmoidbus.h"

#include "appgridconfig.h"
#include "common/appgridconstants.h"
#include "common/dbusnames.h"
#include "common/memorytrim.h"
#include "core/qmltypes.h"
#include "plasmoidadaptor.h"
#include "plugin/plasmoidservice.h"
#include "state/appletmigration.h"
#include "state/sharedsettings.h"
#include "system/standalonecli.h"

#include <KConfig>
#include <KConfigGroup>
#include <KConfigLoader>
#include <QAction>
#include <QKeySequence>
#include <QQuickWindow>
#include <QScreen>
#include <QTimer>

#include <Plasma/Containment>
#include <Plasma/Corona>
#include <PlasmaQuick/AppletQuickItem>

AppGridPlugin::AppGridPlugin(QObject *parent, const KPluginMetaData &data, const QVariantList &args, Variant variant)
    : Plasma::Applet(parent, data, args)
    , m_variant(variant)
{
    // The shared QML names the C++ enums; register them before it loads.
    AppGridQml::registerTypes();
    // As the daemon after its window hid (src/standalone/main.cpp).
    m_trimAfterClose.setSingleShot(true);
    m_trimAfterClose.setInterval(MemoryTrim::AfterHideMs);
    connect(&m_trimAfterClose, &QTimer::timeout, this, &MemoryTrim::now);
    // Do NOT prune/sync this applet's config here: config() is plasmashell's
    // appletsrc, and writing+syncing it from the constructor (before the shell
    // finishes restoring its containments) persists a partial file and resets
    // panel settings. Legacy keys are harmless; leave them.

    // PlasmoidItem::init() connects activated → setExpanded(true). The custom
    // Window mode opens its own window, so drop that connection: expanding
    // even briefly shows the shell's popup for the empty fullRepresentation
    // and raises the applet status, which slides an auto-hiding panel in and
    // out on every Meta press. The QML side still handles activated.
    // The Panel widget keeps it: Plasma's popup is its launcher.
    QTimer::singleShot(0, this, [this]() {
        if (!isPanelVariant()) {
            if (auto *quickItem = PlasmaQuick::AppletQuickItem::itemForApplet(this)) {
                disconnect(this, &Plasma::Applet::activated, quickItem, nullptr);
            }
        }
        // A Launcher widget has the daemon ready before its first opening -
        // added, or swapped in for a Panel widget, at once; at login once
        // the shell has started, not competing with it - unless the
        // settings say never (Ready at login).
        if (!isPanelVariant()) {
            const Plasma::Corona *corona = containment() ? containment()->corona() : nullptr;
            if (!corona || corona->isStartupCompleted()) {
                prewarmDaemon();
            } else {
                connect(corona, &Plasma::Corona::startupCompleted, this, &AppGridPlugin::prewarmDaemon, Qt::SingleShotConnection);
            }
        }
        // Both variants: the daemon delegates its in-process Task Manager pin
        // here, and its settings window edits this widget's panel button.
        registerPlasmoidService();
        openSettingsFromConfigure();
    });
}

AppGridPlugin::~AppGridPlugin()
{
    if (m_plasmoidService) {
        PlasmoidBus::detach(m_plasmoidService, QString::number(id()));
    }
}

QVariantMap AppGridPlugin::buttonAppearance() const
{
    // Read where QML's Plasmoid.configuration keeps it: the applet's schema.
    QVariantMap appearance;
    const KConfigLoader *scheme = configScheme();
    if (!scheme) {
        return appearance;
    }
    for (const QString &key : AppGridFiles::buttonKeys()) {
        if (const KConfigSkeletonItem *item = scheme->findItemByName(key)) {
            const QVariant value = item->property();
            // A url has no D-Bus type: a raw QUrl breaks the a{sv} map.
            appearance.insert(key, value.userType() == QMetaType::QUrl ? QVariant(value.toUrl().toString()) : value);
        }
    }
    return appearance;
}

void AppGridPlugin::applyWidgetSettings(const WidgetSettings &settings)
{
    // Both halves here, in one place (review 2026-12-14, E6-DS: the button
    // was applied in QML, the shortcut in C++). The value is accepted already
    // (WidgetSettings::fromBus); each field is written as its config entry's
    // type - the image is a URL there (R2-DS (Z): this was guessed from the
    // entry's type).
    KConfigLoader *scheme = configScheme();
    bool buttonChanged = false;
    const auto write = [scheme, &buttonChanged](const QString &key, const QVariant &next) {
        KConfigSkeletonItem *item = scheme ? scheme->findItemByName(key) : nullptr;
        if (item && item->property() != next) {
            item->setProperty(next);
            buttonChanged = true;
        }
    };
    if (settings.icon) {
        write(QStringLiteral("icon"), *settings.icon);
    }
    if (settings.useCustomButtonImage) {
        write(QStringLiteral("useCustomButtonImage"), *settings.useCustomButtonImage);
    }
    if (settings.customButtonImage) {
        write(QStringLiteral("customButtonImage"), QUrl(*settings.customButtonImage));
    }
    if (settings.menuLabel) {
        write(QStringLiteral("menuLabel"), *settings.menuLabel);
    }
    // Saving emits configChanged, which Plasmoid.configuration reloads on:
    // the button follows at once.
    if (buttonChanged) {
        scheme->save();
    }
    // The shortcut is the applet's own, not a config key.
    if (settings.shortcut) {
        setGlobalShortcut(QKeySequence::fromString(*settings.shortcut, QKeySequence::PortableText));
    }
}

void AppGridPlugin::registerPlasmoidService()
{
    m_plasmoidService = new AppGridPlasmoidService(this, this);
    // The daemon's pin request goes straight to this applet's QML, which runs the
    // real pin (no controller needed for that).
    connect(m_plasmoidService, &AppGridPlasmoidService::addToTaskManagerRequested, this, [this](const QString &desktopFile) {
        if (!desktopFile.isEmpty()) {
            Q_EMIT addToTaskManagerRequested(desktopFile);
        }
    });
    connect(m_plasmoidService, &AppGridPlasmoidService::setWidgetSettingsRequested, this, &AppGridPlugin::applyWidgetSettings);

    new PlasmoidAdaptor(m_plasmoidService);
    // Its own path addresses THIS plasmoid's button (#191); the shared path and
    // the name serve the corona-only ops (pin, panel screen). PlasmoidBus hands
    // them on when an instance goes, and lets the name go with the last one.
    PlasmoidBus::attach(m_plasmoidService, QString::number(id()));
}

AppGridController *AppGridPlugin::controller()
{
    if (!m_controller) {
        m_controller = new AppGridController(this);
        // The launcher settings, followed by the controller itself.
        m_controller->setConfig(qobject_cast<AppGridConfig *>(launcherConfig()));
        // A live applet hosts the controller, so the Task Manager pin runs
        // in-process (Kicker's ContainmentInterface needs a corona): the
        // controller emits a request this applet forwards to its QML. The
        // standalone daemon leaves this off.
        m_controller->plasmoidClient()->setInProcessPin(true);
        connect(m_controller->plasmoidClient(), &PlasmoidClient::addToTaskManagerRequested, this, &AppGridPlugin::addToTaskManagerRequested);
    }
    return m_controller;
}

QString AppGridPlugin::panelScreenName()
{
    // containment()->screen() is the SHELL's screen index, which need not match
    // QGuiApplication::screens() order on multi-monitor — indexing Qt's list with
    // it picks the wrong output. Read the actual output from the applet's window.
    auto *item = PlasmaQuick::AppletQuickItem::itemForApplet(this);
    if (item && item->window() && item->window()->screen()) {
        return item->window()->screen()->name();
    }
    return {};
}

void AppGridPlugin::openSettingsFromConfigure()
{
    // "Configure AppGrid…" (the context menu, the panel's edit mode) opens the
    // launcher's settings window, which also edits this widget's button and
    // shortcut - Plasma's own dialog would only hold those. It takes Plasma's
    // text, icon and state; Plasma finds it by name from then on (locking the
    // widgets disables it as it did Plasma's).
    const QAction *plasmaConfigure = internalAction(QStringLiteral("configure"));
    if (!plasmaConfigure) {
        return;
    }
    auto *configure = new QAction(plasmaConfigure->icon(), plasmaConfigure->text(), this);
    configure->setEnabled(plasmaConfigure->isEnabled());
    configure->setShortcut(plasmaConfigure->shortcut());
    connect(configure, &QAction::triggered, this, &AppGridPlugin::configureStandaloneWindow);
    setInternalAction(QStringLiteral("configure"), configure);
}

void AppGridPlugin::popupShown(bool shown)
{
    if (shown) {
        m_trimAfterClose.stop();
    } else {
        m_trimAfterClose.start();
    }
}

void AppGridPlugin::prewarmDaemon()
{
    const auto *settings = qobject_cast<AppGridConfig *>(launcherConfig());
    if (settings && settings->daemonAtLogin() != AppGrid::Standalone::DaemonAtLoginNever) {
        StandaloneClient::prewarm();
    }
}

void AppGridPlugin::configureStandaloneWindow()
{
    // The settings in a process of their own: no daemon needed for them, a
    // Panel widget's least of all (SettingsProcess).
    StandaloneClient::openSettings(QString::number(id()));
}

void AppGridPlugin::migrateConfigToStandalone()
{
    {
        KConfig appgridrc(AppGridFiles::config());
        // 1.9 kept the hidden apps per widget: take in
        // every AppGrid widget's at once (review 2026-12-14, C2-GLM).
        QList<KConfigGroup> others;
        const Plasma::Corona *corona = containment() ? containment()->corona() : nullptr;
        if (corona) {
            const auto containments = corona->containments();
            for (const Plasma::Containment *c : containments) {
                const auto applets = c->applets();
                for (Plasma::Applet *applet : applets) {
                    const QString id = applet->pluginMetaData().pluginId();
                    if (applet == this || !id.startsWith(AppGrid::ApplicationId)) {
                        continue;
                    }
                    // A 1.9 launcher widget first (kept as a placeholder
                    // under its old plugin id): it is the one being replaced.
                    if (id == AppGrid::ApplicationId) {
                        others.prepend(applet->config().group(QStringLiteral("General")));
                    } else {
                        others.append(applet->config().group(QStringLiteral("General")));
                    }
                }
            }
        }
        AppletMigration::copySettingsToStandalone(config().group(QStringLiteral("General")), appgridrc, others);
    }
    // The shared settings may already be read: take in what was just copied.
    if (m_sharedSettings) {
        m_sharedSettings->reload();
    }
}

QObject *AppGridPlugin::launcherConfig()
{
    if (!m_sharedSettings) {
        m_sharedSettings = new SharedSettings(this);
    }
    return m_sharedSettings->config();
}

void AppGridPlugin::toggleStandaloneWindow()
{
    // This plasmoid owns the launcher session it opens, so the launcher's
    // Settings action edits this plasmoid's panel button (#191).
    m_standalone.triggerAsOwner(QString::number(id()), AppGrid::Dbus::MethodToggle);
}
