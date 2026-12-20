/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Unit tests for the DiscoverBackends install-source ↔ backend ↔ tool
    mapping extracted from AppGridPlugin.
*/

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QScopeGuard>
#include <QTemporaryDir>
#include <QTest>

#include "system/discoverbackends.h"

class TestDiscoverBackends : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void forInstallSource_maps();
    void toolForBackend_maps();
    void isBackendInstalled_falseForUnknown();
    void isBackendInstalled_needsPluginToolAndService();
};

void TestDiscoverBackends::forInstallSource_maps()
{
    using namespace DiscoverBackends;
    QCOMPARE(forInstallSource(QStringLiteral("System")), QStringLiteral("packagekit"));
    QCOMPARE(forInstallSource(QStringLiteral("Flatpak")), QStringLiteral("flatpak"));
    QCOMPARE(forInstallSource(QStringLiteral("Snap")), QStringLiteral("snap"));
    QVERIFY(forInstallSource(QStringLiteral("Web App")).isEmpty());
    QVERIFY(forInstallSource(QString()).isEmpty());
}

void TestDiscoverBackends::toolForBackend_maps()
{
    using namespace DiscoverBackends;
    QCOMPARE(toolForBackend(QStringLiteral("flatpak")), QStringLiteral("flatpak"));
    QCOMPARE(toolForBackend(QStringLiteral("snap")), QStringLiteral("snap"));
    // PackageKit is gated by a D-Bus service, not a CLI.
    QVERIFY(toolForBackend(QStringLiteral("packagekit")).isEmpty());
}

void TestDiscoverBackends::isBackendInstalled_falseForUnknown()
{
    // No "nonexistent-backend.so" in any library path → false, deterministic.
    QVERIFY(!DiscoverBackends::isBackendInstalled(QStringLiteral("nonexistent")));
}

namespace
{
bool touch(const QString &path, bool executable = false)
{
    QDir().mkpath(QFileInfo(path).path());
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        return false;
    }
    file.close();
    return !executable || file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
}
}

// "Manage in Discover" is offered only where it can work: Discover has the
// backend's plugin, and what the backend drives is there - the flatpak or
// snap tool, PackageKit's system service; a backend with neither, its
// plugin alone.
void TestDiscoverBackends::isBackendInstalled_needsPluginToolAndService()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const QStringList libraryPaths = QCoreApplication::libraryPaths();
    const QByteArray path = qgetenv("PATH");
    const QByteArray dataDirs = qgetenv("XDG_DATA_DIRS");
    const auto restore = qScopeGuard([&]() {
        QCoreApplication::setLibraryPaths(libraryPaths);
        qputenv("PATH", path);
        qputenv("XDG_DATA_DIRS", dataDirs);
    });
    QCoreApplication::setLibraryPaths({root.filePath(QStringLiteral("plugins"))});
    qputenv("PATH", QFile::encodeName(root.filePath(QStringLiteral("bin"))));
    qputenv("XDG_DATA_DIRS", QFile::encodeName(root.filePath(QStringLiteral("share"))));
    const auto plugin = [&root](const char *backend) {
        return touch(root.filePath(QStringLiteral("plugins/discover/%1-backend.so").arg(QLatin1String(backend))));
    };

    QVERIFY(!DiscoverBackends::isBackendInstalled(QStringLiteral("flatpak")));
    QVERIFY(plugin("flatpak"));
    QVERIFY(!DiscoverBackends::isBackendInstalled(QStringLiteral("flatpak"))); // no flatpak tool
    QVERIFY(touch(root.filePath(QStringLiteral("bin/flatpak")), true));
    QVERIFY(DiscoverBackends::isBackendInstalled(QStringLiteral("flatpak")));

    QVERIFY(plugin("packagekit"));
    QVERIFY(!DiscoverBackends::isBackendInstalled(QStringLiteral("packagekit"))); // no service
    QVERIFY(touch(root.filePath(QStringLiteral("share/dbus-1/system-services/org.freedesktop.PackageKit.service"))));
    QVERIFY(DiscoverBackends::isBackendInstalled(QStringLiteral("packagekit")));

    QVERIFY(plugin("fwupd"));
    QVERIFY(DiscoverBackends::isBackendInstalled(QStringLiteral("fwupd"))); // drives nothing to look for
}

QTEST_GUILESS_MAIN(TestDiscoverBackends)
#include "test_discoverbackends.moc"
