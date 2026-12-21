/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    MenuScanner::scan against a real XDG menu: a private menu file and data
    dir, so the walk sees only this test's apps. Pins what lives in the walk
    itself - a folder for every level, the folder an app is reached through,
    the top-level caption a nested app inherits as its system-mode category,
    and that hidden apps never come out.
*/

#include "apps/appfiltermodel.h"
#include "apps/appmodel.h"
#include "apps/appmodelassembly.h"
#include "menu/categoryrowsmodel.h"
#include "menu/menuscanner.h"

#include <KSycoca>
#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

class TestMenuWalk : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_dataDirs;
    QString m_applications;
    QString m_directories;

    void writeApp(const QString &id, const QByteArray &extra)
    {
        QFile file(m_applications + QLatin1Char('/') + id);
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write("[Desktop Entry]\nType=Application\nName=" + id.toUtf8() + "\nExec=true\n" + extra);
    }

    static const AppEntry *find(const MenuScanner::RawScan &scan, const QString &id, const QString &relPath)
    {
        for (const auto &entry : scan.occurrences) {
            if (entry.storageId == id && entry.folders == QStringList{relPath}) {
                return &entry;
            }
        }
        return nullptr;
    }

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        qputenv("XDG_DATA_DIRS", m_dataDirs.path().toUtf8());
        qputenv("XDG_MENU_PREFIX", "appgrid-menuwalk-test-");
        // OnlyShowIn/NotShowIn are read against it (hiddenAppsNeverComeOut).
        qputenv("XDG_CURRENT_DESKTOP", "KDE");
        const QString menus = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/menus");
        QVERIFY(QDir().mkpath(menus));
        QFile menu(menus + QStringLiteral("/appgrid-menuwalk-test-applications.menu"));
        QVERIFY(menu.open(QIODevice::WriteOnly | QIODevice::Truncate));
        // Office > Writing nested, Utility at the root.
        menu.write(
            "<!DOCTYPE Menu PUBLIC \"-//freedesktop//DTD Menu 1.0//EN\" "
            "\"http://www.freedesktop.org/standards/menu-spec/1.0/menu.dtd\">\n"
            "<Menu><Name>Applications</Name><DefaultAppDirs/><DefaultDirectoryDirs/>"
            "<Menu><Name>Office</Name><Include><Category>Office</Category></Include>"
            "<Menu><Name>Writing</Name><Include><Category>WordProcessor</Category></Include></Menu>"
            "</Menu>"
            // Captioned by its .directory: the caption is the shown name, the
            // folder the category's key.
            "<Menu><Name>Alpha</Name><Directory>appgrid-menuwalk-alpha.directory</Directory>"
            "<Include><Category>Education</Category></Include></Menu>"
            "<Menu><Name>Zeta</Name><Include><Category>Game</Category></Include>"
            // Apps as kmenuedit orders them: not alphabetical either.
            "<Layout><Filename>appgrid-menuwalk-game.desktop</Filename>"
            "<Filename>appgrid-menuwalk-arcade.desktop</Filename><Merge type=\"files\"/></Layout></Menu>"
            "<Include><Category>Utility</Category></Include>"
            // The order as kmenuedit writes it: not alphabetical.
            "<Layout><Menuname>Zeta</Menuname><Menuname>Office</Menuname><Menuname>Alpha</Menuname>"
            "<Merge type=\"files\"/></Layout>"
            "</Menu>\n");
        menu.close();
        m_applications = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/applications");
        QVERIFY(QDir().mkpath(m_applications));
        m_directories = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/desktop-directories");
        QVERIFY(QDir().mkpath(m_directories));
        QFile directory(m_directories + QStringLiteral("/appgrid-menuwalk-alpha.directory"));
        QVERIFY(directory.open(QIODevice::WriteOnly | QIODevice::Truncate));
        directory.write("[Desktop Entry]\nType=Directory\nName=Lernen\n");
        directory.close();
        writeApp(QStringLiteral("appgrid-menuwalk-writer.desktop"), "Categories=WordProcessor;\n");
        writeApp(QStringLiteral("appgrid-menuwalk-sheet.desktop"), "Categories=Office;\n");
        writeApp(QStringLiteral("appgrid-menuwalk-tool.desktop"), "Categories=Utility;\n");
        writeApp(QStringLiteral("appgrid-menuwalk-hidden.desktop"), "Categories=Office;\nNoDisplay=true\n");
        writeApp(QStringLiteral("appgrid-menuwalk-gnome.desktop"), "Categories=Office;\nOnlyShowIn=GNOME;\n");
        writeApp(QStringLiteral("appgrid-menuwalk-notkde.desktop"), "Categories=Office;\nNotShowIn=KDE;\n");
        writeApp(QStringLiteral("appgrid-menuwalk-kdeonly.desktop"), "Categories=Utility;\nOnlyShowIn=KDE;\n");
        writeApp(QStringLiteral("appgrid-menuwalk-deleted.desktop"), "Categories=Office;\nHidden=true\n");
        writeApp(QStringLiteral("appgrid-menuwalk-notinstalled.desktop"), "Categories=Office;\nTryExec=appgrid-no-such-program\n");
        // GenericNames the other way round from the names.
        writeApp(QStringLiteral("appgrid-menuwalk-learn.desktop"), "Categories=Education;\nGenericName=Zzz\n");
        writeApp(QStringLiteral("appgrid-menuwalk-quiz.desktop"), "Categories=Education;\nGenericName=Aaa\n");
        writeApp(QStringLiteral("appgrid-menuwalk-game.desktop"), "Categories=Game;\n");
        writeApp(QStringLiteral("appgrid-menuwalk-arcade.desktop"), "Categories=Game;\n");
        // An Icon= that is a URL: never fetched (review 2026-12-13, F21-MI).
        writeApp(QStringLiteral("appgrid-menuwalk-remote-icon.desktop"), "Categories=Utility;\nIcon=http://127.0.0.1:9/evil.png\n");
        KSycoca::self()->ensureCacheValid();
    }

    void cleanupTestCase()
    {
        QDir(m_applications).removeRecursively();
        QDir(m_directories).removeRecursively();
    }

    void foldersForEveryLevel()
    {
        const auto scan = MenuScanner::scan();
        QStringList paths;
        for (const auto &folder : scan.folders) {
            paths << folder.relPath;
        }
        QVERIFY2(paths.contains(QStringLiteral("Office/")), qPrintable(paths.join(u',')));
        QVERIFY2(paths.contains(QStringLiteral("Office/Writing/")), qPrintable(paths.join(u',')));
    }

    void appsSitInTheFolderTheyAreReachedThrough()
    {
        const auto scan = MenuScanner::scan();
        QVERIFY(find(scan, QStringLiteral("appgrid-menuwalk-writer.desktop"), QStringLiteral("Office/Writing/")));
        QVERIFY(find(scan, QStringLiteral("appgrid-menuwalk-sheet.desktop"), QStringLiteral("Office/")));
        QVERIFY(find(scan, QStringLiteral("appgrid-menuwalk-tool.desktop"), QString()));
    }

    void nestedAppsInheritTheTopLevelFolder()
    {
        // The first-level group is the category, at any depth, keyed by its
        // folder; the root apps are "Other".
        const auto scan = MenuScanner::scan();
        const AppEntry *writer = find(scan, QStringLiteral("appgrid-menuwalk-writer.desktop"), QStringLiteral("Office/Writing/"));
        QVERIFY(writer);
        QCOMPARE(writer->categories, QStringList{QStringLiteral("Office")});
        const AppEntry *learn = find(scan, QStringLiteral("appgrid-menuwalk-learn.desktop"), QStringLiteral("Alpha/"));
        QVERIFY(learn);
        QCOMPARE(learn->categories, QStringList{QStringLiteral("Alpha")}); // not "Lernen"
        const AppEntry *tool = find(scan, QStringLiteral("appgrid-menuwalk-tool.desktop"), QString());
        QVERIFY(tool);
        QCOMPARE(tool->categories, QStringList{QStringLiteral("Other")});
    }

    // The model serves the categories by key and names them by caption: the
    // search matches the name, the views select by key.
    void theModelKeysAndNamesItsCategories()
    {
        AppModel apps;
        QVERIFY(QMetaObject::invokeMethod(&apps, "reload"));
        QVERIFY2(apps.categories().contains(QStringLiteral("Alpha")), qPrintable(apps.categories().join(u',')));
        QVERIFY(!apps.categories().contains(QStringLiteral("Lernen")));
        QCOMPARE(apps.categoryName(QStringLiteral("Alpha")), QStringLiteral("Lernen"));
        QCOMPARE(apps.categoryMenuPath(QStringLiteral("Alpha")), QStringLiteral("Alpha"));
        QCOMPARE(apps.categoryName(QStringLiteral("Other")), MenuScanner::rootCategoryLabel());
        QVERIFY(apps.categoryMenuPath(QStringLiteral("Other")).isEmpty());
        for (int row = 0; row < apps.rowCount(); ++row) {
            const QModelIndex index = apps.index(row, 0);
            if (index.data(AppModel::StorageIdRole).toString() == QLatin1String("appgrid-menuwalk-learn.desktop")) {
                QCOMPARE(index.data(AppModel::CategoriesRole).toStringList(), QStringList{QStringLiteral("Alpha")});
                QCOMPARE(index.data(AppModel::CategoryNamesRole).toStringList(), QStringList{QStringLiteral("Lernen")});
                QCOMPARE(index.data(AppModel::FoldersRole).toStringList(), QStringList{QStringLiteral("Alpha/")});
                return;
            }
        }
        QFAIL("the app is not in the model");
    }

    // The whole chain on a real menu: Office's section shows its own app,
    // then its Writing subfolder under a sub-header named by the menu.
    void theSectionsShowTheMenusSubfolders()
    {
        AppModel apps;
        QVERIFY(QMetaObject::invokeMethod(&apps, "reload"));
        AppFilterModel filter;
        filter.setSourceModel(&apps);
        CategoryRowsModel rows;
        rows.setMenu(apps.categories(), apps.menuFolders());
        rows.setSourceModel(&filter);
        rows.setColumns(8);
        rows.setActive(true);
        const int office = rows.rowForCategory(QStringLiteral("Office"));
        QVERIFY(office >= 0);
        const auto ids = [&rows](const QModelIndex &row) {
            QStringList out;
            const int first = row.data(CategoryRowsModel::FirstIndexRole).toInt();
            for (int i = 0; i < row.data(CategoryRowsModel::CellsRole).toInt(); ++i) {
                out << rows.storageIdAt(first + i);
            }
            return out;
        };
        QCOMPARE(ids(rows.index(office + 1, 0)), QStringList{QStringLiteral("appgrid-menuwalk-sheet.desktop")});
        const QModelIndex subheader = rows.index(office + 2, 0);
        QVERIFY(subheader.data(CategoryRowsModel::IsSubheaderRole).toBool());
        QCOMPARE(subheader.data(CategoryRowsModel::TitleRole).toString(), QStringLiteral("Writing"));
        QCOMPARE(ids(rows.index(office + 3, 0)), QStringList{QStringLiteral("appgrid-menuwalk-writer.desktop")});
        // Zeta's apps in the menu editor's order, not the alphabet's (#223).
        const int zeta = rows.rowForCategory(QStringLiteral("Zeta"));
        QCOMPARE(ids(rows.index(zeta + 1, 0)),
                 (QStringList{QStringLiteral("appgrid-menuwalk-game.desktop"), QStringLiteral("appgrid-menuwalk-arcade.desktop")}));
    }

    // The walk follows the menu as authored (its <Layout>), not the
    // alphabet: the folders and the category list (#223).
    void keepsTheMenuOrder()
    {
        const auto scan = MenuScanner::scan();
        QStringList topLevel;
        for (const auto &folder : scan.folders) {
            if (folder.relPath.count(QLatin1Char('/')) == 1) {
                topLevel << folder.name;
            }
        }
        QCOMPARE(topLevel, (QStringList{QStringLiteral("Zeta"), QStringLiteral("Office"), QStringLiteral("Lernen")}));
        const auto assembled = AppModelAssembly::assemble(scan.occurrences);
        QCOMPARE(assembled.categories.mid(0, 3), (QStringList{QStringLiteral("Zeta"), QStringLiteral("Office"), QStringLiteral("Alpha")}));
    }

    // The apps too: in the menu editor's order where it gives one, else by
    // the name shown - not by GenericName (#223).
    void appsKeepTheMenuOrder()
    {
        const auto scan = MenuScanner::scan();
        QStringList order;
        for (const auto &entry : scan.occurrences) {
            order << entry.storageId;
        }
        const auto before = [&order](const char *first, const char *second) {
            return order.indexOf(QLatin1String(first)) < order.indexOf(QLatin1String(second));
        };
        QVERIFY2(before("appgrid-menuwalk-game.desktop", "appgrid-menuwalk-arcade.desktop"), qPrintable(order.join(u',')));
        QVERIFY2(before("appgrid-menuwalk-learn.desktop", "appgrid-menuwalk-quiz.desktop"), qPrintable(order.join(u',')));
        const auto assembled = AppModelAssembly::assemble(scan.occurrences);
        int game = -1;
        int arcade = -1;
        for (const auto &app : assembled.apps) {
            if (app.storageId == QLatin1String("appgrid-menuwalk-game.desktop")) {
                game = app.menuPositions.value(0, -1);
            } else if (app.storageId == QLatin1String("appgrid-menuwalk-arcade.desktop")) {
                arcade = app.menuPositions.value(0, -1);
            }
        }
        QVERIFY(game >= 0 && game < arcade);
    }

    void aUrlIconIsDropped()
    {
        const auto scan = MenuScanner::scan();
        const AppEntry *app = find(scan, QStringLiteral("appgrid-menuwalk-remote-icon.desktop"), QString());
        QVERIFY(app);
        QVERIFY2(app->icon.isEmpty(), qPrintable(app->icon));
    }

    // NoDisplay, and an app for another desktop (OnlyShowIn, NotShowIn),
    // never come out: KService::noDisplay() covers all three, as
    // docs/freedesktop.md says (review 2026-12-15, A9-SO). One for KDE does.
    void hiddenAppsNeverComeOut()
    {
        const auto scan = MenuScanner::scan();
        const QStringList hidden{QStringLiteral("appgrid-menuwalk-hidden.desktop"),
                                 QStringLiteral("appgrid-menuwalk-gnome.desktop"),
                                 QStringLiteral("appgrid-menuwalk-notkde.desktop"),
                                 QStringLiteral("appgrid-menuwalk-deleted.desktop"),
                                 QStringLiteral("appgrid-menuwalk-notinstalled.desktop")};
        for (const auto &entry : scan.occurrences) {
            QVERIFY2(!hidden.contains(entry.storageId), qPrintable(entry.storageId));
        }
        QVERIFY(find(scan, QStringLiteral("appgrid-menuwalk-kdeonly.desktop"), QString()));
    }
};

QTEST_GUILESS_MAIN(TestMenuWalk)
#include "test_menuwalk.moc"
