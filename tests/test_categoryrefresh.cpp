/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The category bar rebuilds its tabs on AppFilterModel::categoriesChanged.
    An app installed with a category the menu did not have yet must announce
    it, once KSycoca has rebuilt; an app-list change that leaves the
    categories as they were must not.
*/

#include "apps/appfiltermodel.h"
#include "apps/appmodel.h"

#include <KService>
#include <KSycoca>
#include <QDir>
#include <QFile>
#include <QSaveFile>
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
    QString m_directories;
    QString m_menu;

    void writeApp(const QString &id, const QByteArray &categories)
    {
        QFile file(m_applications + QLatin1Char('/') + id);
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write("[Desktop Entry]\nType=Application\nName=" + id.toUtf8() + "\nExec=true\nCategories=" + categories + "\n");
    }

    void writeMenu()
    {
        QSaveFile menu(m_menu);
        QVERIFY(menu.open(QIODevice::WriteOnly));
        menu.write(
            "<!DOCTYPE Menu PUBLIC \"-//freedesktop//DTD Menu 1.0//EN\" "
            "\"http://www.freedesktop.org/standards/menu-spec/1.0/menu.dtd\">\n"
            "<Menu><Name>Applications</Name><DefaultAppDirs/><DefaultDirectoryDirs/>"
            // The categories are the menu's groups (an empty one is not
            // shown): Games has no app until the test installs one.
            "<Menu><Name>Utilities</Name><Include><Category>Utility</Category></Include></Menu>"
            "<Menu><Name>Games</Name><Directory>appgrid-category-games.directory</Directory>"
            "<Include><Category>Game</Category></Include></Menu>"
            "</Menu>\n");
        QVERIFY(menu.commit());
    }

    // The Games folder's caption, written as the menu editor saves it: a new
    // file renamed over the old, and its menu file saved with it (which is
    // what KSycoca watches).
    void nameGames(const QByteArray &name)
    {
        QSaveFile file(m_directories + QStringLiteral("/appgrid-category-games.directory"));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("[Desktop Entry]\nType=Directory\nName=" + name + "\n");
        QVERIFY(file.commit());
    }

    static bool installed(const QString &id)
    {
        KSycoca::self()->ensureCacheValid();
        return KService::serviceByStorageId(id);
    }

private Q_SLOTS:
    void initTestCase()
    {
        // Only this test's apps: no system data dirs, a menu with two groups,
        // all before anything opens KSycoca.
        QStandardPaths::setTestModeEnabled(true);
        qputenv("XDG_DATA_DIRS", m_dataDirs.path().toUtf8());
        qputenv("XDG_MENU_PREFIX", "appgrid-category-test-");
        const QString menus = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/menus");
        QVERIFY(QDir().mkpath(menus));
        m_menu = menus + QStringLiteral("/appgrid-category-test-applications.menu");
        writeMenu();
        m_applications = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/applications");
        QVERIFY(QDir().mkpath(m_applications));
        // The system's, as a package installs it: one in the user's own
        // folder alone is a category the user made (AppModel, U6).
        m_directories = m_dataDirs.path() + QStringLiteral("/desktop-directories");
        QVERIFY(QDir().mkpath(m_directories));
        nameGames("Games");
        writeApp(QStringLiteral("appgrid-category-tool.desktop"), "Utility;");
        KSycoca::self()->ensureCacheValid();
    }

    void cleanupTestCase()
    {
        QDir(m_applications).removeRecursively();
        QDir(m_directories).removeRecursively();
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

        // The folder renamed in the menu editor: the same key, a new name -
        // the bar must learn of it too, or its tab keeps the old one.
        QTest::qSleep(1100);
        nameGames("Spiele");
        writeMenu();
        QTRY_COMPARE((KSycoca::self()->ensureCacheValid(), filter.categoryName(QStringLiteral("Games"))), QStringLiteral("Spiele"));
        QVERIFY(filter.categories().contains(QStringLiteral("Games")));
        QCOMPARE(announced.count(), 2);
    }
};

QTEST_GUILESS_MAIN(TestCategoryRefresh)

#include "test_categoryrefresh.moc"
