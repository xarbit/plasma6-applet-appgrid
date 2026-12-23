/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "state/sharedsettings.h"

#include "appgridconfig.h"

#include <KConfigWatcher>
#include <KCoreConfigSkeleton>
#include <KDirWatch>

#include <QStandardPaths>

SharedSettings::SharedSettings(QObject *parent)
    : QObject(parent)
    , m_settings(new AppGridConfig)
{
    m_settings->setParent(this);
    follow(m_settings, this);
}

SharedSettings::~SharedSettings() = default;

void SharedSettings::reload()
{
    reread(m_settings);
}

void SharedSettings::reread(AppGridConfig *config)
{
    config->sharedConfig()->reparseConfiguration();
    // Each value that changed emits its own notify signal.
    config->read();
}

namespace
{
// The change notification's watcher, as long as its owner lives.
class WatcherHolder : public QObject
{
public:
    using QObject::QObject;
    KConfigWatcher::Ptr watcher;
};
}

void SharedSettings::follow(AppGridConfig *config, QObject *owner, const std::function<bool()> &mayReload)
{
    const auto reload = [config, mayReload]() {
        if (!mayReload || mayReload()) {
            reread(config);
        }
    };
    // Each save says so (Notifiers=true, appgridconfig.kcfgc), and one heard
    // is read at once, wherever it came from: the settings window's Apply,
    // the launcher's own change.
    auto *holder = new WatcherHolder(owner);
    holder->watcher = KConfigWatcher::create(config->sharedConfig());
    // While the settings live: the holder, its owner's, may outlast them
    // (review 2026-12-21, D1).
    QObject::connect(holder->watcher.data(), &KConfigWatcher::configChanged, config, reload);
    // A write that says nothing (a hand edit): the file itself; a save
    // replaces it (created) or rewrites it (dirty).
    const QString name = config->sharedConfig()->name();
    const QString path =
        name.startsWith(QLatin1Char('/')) ? name : QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QLatin1Char('/') + name;
    auto *watch = new KDirWatch(owner);
    watch->addFile(path);
    QObject::connect(watch, &KDirWatch::dirty, config, reload);
    QObject::connect(watch, &KDirWatch::created, config, reload);
}

QVariantMap SharedSettings::ranges(const KCoreConfigSkeleton &config)
{
    QVariantMap out;
    const auto items = config.items();
    for (const KConfigSkeletonItem *item : items) {
        const QVariant min = item->minValue();
        const QVariant max = item->maxValue();
        if (min.isValid() && max.isValid()) {
            out.insert(item->name(), QVariantMap{{QStringLiteral("min"), min}, {QStringLiteral("max"), max}});
        }
    }
    return out;
}
