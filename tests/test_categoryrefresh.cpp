/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The category bar rebuilds its tabs on AppFilterModel::categoriesChanged.
    An app installed with a category the menu did not have yet must announce
    it, once KSycoca has rebuilt; an app-list change that leaves the
    categories as they were must not.
*/

#include "appfiltermodel.h"
#include "appmodel.h"

#include <KService>
#include <KSycoca>
#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

class TestCategoryRefresh : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_dataDirs;
    QString m_applications;

    void writeApp(const QString &id, const QByteArray &categories)
    {
        QFile file(m_applications + QLatin1Char('/') + id);
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write("[Desktop Entry]\nType=Application\nName=" + id.toUtf8() + "\nExec=true\nCategories=" + categories + "\n");
    }

    static bool installed(const QString &id)
    {
        KSycoca::self()->ensureCacheValid();
        return KService::serviceByStorageId(id);
    }

private Q_SLOTS:
    void initTestCase()
    {
        // Only this test's apps: no system data dirs, a menu that takes every
        // app, all before anything opens KSycoca.
        QStandardPaths::setTestModeEnabled(true);
        qputenv("XDG_DATA_DIRS", m_dataDirs.path().toUtf8());
        qputenv("XDG_MENU_PREFIX", "appgrid-category-test-");
        const QString menus = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/menus");
        QVERIFY(QDir().mkpath(menus));
        QFile menu(menus + QStringLiteral("/appgrid-category-test-applications.menu"));
        QVERIFY(menu.open(QIODevice::WriteOnly | QIODevice::Truncate));
        menu.write(
            "<!DOCTYPE Menu PUBLIC \"-//freedesktop//DTD Menu 1.0//EN\" "
            "\"http://www.freedesktop.org/standards/menu-spec/1.0/menu.dtd\">\n"
            "<Menu><Name>Applications</Name><DefaultAppDirs/><DefaultDirectoryDirs/>"
            "<Include><All/></Include></Menu>\n");
        menu.close();
        m_applications = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/applications");
        QVERIFY(QDir().mkpath(m_applications));
        writeApp(QStringLiteral("appgrid-category-tool.desktop"), "Utility;");
        KSycoca::self()->ensureCacheValid();
    }

    void cleanupTestCase()
    {
        QDir(m_applications).removeRecursively();
    }

    // Same harness, a listing rule: Exec is optional for a D-Bus activatable
    // entry (Desktop Entry Spec), so such an app is listed.
    void dbusActivatableAppWithoutExecIsListed()
    {
        QTest::qSleep(1100); // KSycoca compares directory times to the second
        QFile file(m_applications + QStringLiteral("/appgrid-category-dbus.desktop"));
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write("[Desktop Entry]\nType=Application\nName=DBus Only\nDBusActivatable=true\nCategories=Utility;\n");
        file.close();
        QTRY_VERIFY(installed(QStringLiteral("appgrid-category-dbus.desktop")));
        AppModel apps;
        QVERIFY(QMetaObject::invokeMethod(&apps, "reload"));
        bool found = false;
        for (int row = 0; row < apps.rowCount(); ++row) {
            found = found || apps.index(row).data(AppModel::StorageIdRole).toString() == QStringLiteral("appgrid-category-dbus.desktop");
        }
        QVERIFY(found);
        QFile::remove(file.fileName());
    }

    void aNewCategoryIsAnnounced()
    {
        AppModel apps;
        AppFilterModel filter;
        filter.setSourceModel(&apps);
        QVERIFY(QMetaObject::invokeMethod(&apps, "reload"));
        QVERIFY2(filter.categories().contains(QStringLiteral("Utilities")), qPrintable(filter.categories().join(u',')));
        QVERIFY(!filter.categories().contains(QStringLiteral("Games")));
        QSignalSpy announced(&filter, &AppFilterModel::categoriesChanged);

        // A second app in the same category: the list stays, nothing to announce.
        QTest::qSleep(1100); // KSycoca compares directory times to the second
        writeApp(QStringLiteral("appgrid-category-tool2.desktop"), "Utility;");
        QTRY_VERIFY(installed(QStringLiteral("appgrid-category-tool2.desktop")));
        QTRY_COMPARE(apps.rowCount(), 2);
        QCOMPARE(announced.count(), 0);

        // An app in a new category: the bar must learn of it.
        QTest::qSleep(1100);
        writeApp(QStringLiteral("appgrid-category-game.desktop"), "Game;");
        QTRY_VERIFY(installed(QStringLiteral("appgrid-category-game.desktop")));
        QTRY_VERIFY(filter.categories().contains(QStringLiteral("Games")));
        QCOMPARE(announced.count(), 1);
    }
};

QTEST_GUILESS_MAIN(TestCategoryRefresh)

#include "test_categoryrefresh.moc"
