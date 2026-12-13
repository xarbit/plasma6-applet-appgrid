/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "sharedsettings.h"

#include "appgridconfig.h"

#include <KDirWatch>

#include <QStandardPaths>

SharedSettings::SharedSettings(QObject *parent)
    : QObject(parent)
    , m_settings(new AppGridConfig)
{
    m_settings->setParent(this);
    // The daemon saves with a plain KConfig write (no change notification), so
    // watch the file itself; a save replaces it (created) or rewrites it (dirty).
    const QString name = m_settings->sharedConfig()->name();
    const QString path =
        name.startsWith(QLatin1Char('/')) ? name : QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QLatin1Char('/') + name;
    auto *watch = new KDirWatch(this);
    watch->addFile(path);
    connect(watch, &KDirWatch::dirty, this, &SharedSettings::reload);
    connect(watch, &KDirWatch::created, this, &SharedSettings::reload);
}

SharedSettings::~SharedSettings() = default;

void SharedSettings::reload()
{
    m_settings->sharedConfig()->reparseConfiguration();
    // Each value that changed emits its own notify signal.
    m_settings->read();
}
