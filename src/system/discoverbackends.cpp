/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "system/discoverbackends.h"
#include "apps/installsource.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QStandardPaths>

namespace DiscoverBackends
{
QString forInstallSource(const QString &source)
{
    if (source == InstallSource::System) {
        return QStringLiteral("packagekit");
    }
    if (source == InstallSource::Flatpak) {
        return QStringLiteral("flatpak");
    }
    if (source == InstallSource::Snap) {
        return QStringLiteral("snap");
    }
    return {};
}

QString toolForBackend(const QString &backend)
{
    if (backend == QLatin1String("flatpak")) {
        return QStringLiteral("flatpak");
    }
    if (backend == QLatin1String("snap")) {
        return QStringLiteral("snap");
    }
    return {};
}

namespace
{
// PackageKit registers a D-Bus-activated system service; the service file is
// the reliable "installed" signal — the daemon lives in libexec and the CLI
// may be absent. Looked up in the XDG data dirs, not two hard-coded prefixes
// (NixOS and others put it elsewhere; review 2026-12-13, A8-MI).
bool packageKitServicePresent()
{
    return !QStandardPaths::locate(QStandardPaths::GenericDataLocation, QStringLiteral("dbus-1/system-services/org.freedesktop.PackageKit.service")).isEmpty();
}
}

bool isBackendInstalled(const QString &name)
{
    const QString relPath = QStringLiteral("discover/") + name + QStringLiteral("-backend.so");
    bool pluginFound = false;
    for (const auto &dir : QCoreApplication::libraryPaths()) {
        if (QFileInfo::exists(dir + QLatin1Char('/') + relPath)) {
            pluginFound = true;
            break;
        }
    }
    if (!pluginFound) {
        return false;
    }

    if (name == QLatin1String("packagekit")) {
        return packageKitServicePresent();
    }

    const QString tool = toolForBackend(name);
    return tool.isEmpty() || !QStandardPaths::findExecutable(tool).isEmpty();
}
}
