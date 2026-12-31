/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    What KDE's menu reading (KSycoca, KServiceGroup) does with the user's
    menu file and .directory copies, as docs/menu-editing.md writes them:
    the facts the menu editing builds on, pinned. A system menu in the
    config dirs merges a user file from the writable config dir, as
    plasma-applications.menu merges applications-kmenuedit.menu; each test
    writes that file and reads the menu back through MenuScanner::scan.
*/

#include "apps/appmodel.h"
#include "menu/menuedits.h"
#include "menu/menuscanner.h"
#include "menu/menustore.h"
#include "menu/menutreemodel.h"
#include "menu/menutreesource.h"

#include <KSycoca>
#include <QDir>
#include <QFile>
#include <QSaveFile>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

namespace
{
// The session's language for the captions: set before anything reads it.
void germanSession()
{
    qputenv("LANGUAGE", "de");
    qputenv("LANG", "de_DE.UTF-8");
    qputenv("LC_ALL", "de_DE.UTF-8");
}
Q_CONSTRUCTOR_FUNCTION(germanSession)

// KSycoca looks at the folders' times at most every ~1.5 s; with margin.
constexpr int s_checkInterval = 2000;

const QByteArray s_header =
    "<!DOCTYPE Menu PUBLIC \"-//freedesktop//DTD Menu 1.0//EN\" "
    "\"http://www.freedesktop.org/standards/menu-spec/1.0/menu.dtd\">\n";
}

class TestMenuSpec : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_system;
    QString m_userMenu;
    QString m_userDirectories;

    // Written as a new file renamed into place, as MenuStore will (and
    // kmenuedit does): KSycoca notices a change by its folder's time, which
    // a file rewritten in place does not move.
    static void writeFile(const QString &path, const QByteArray &content)
    {
        QVERIFY(QDir().mkpath(QFileInfo(path).path()));
        QSaveFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(content);
        QVERIFY(file.commit());
    }

    void writeApp(const QString &id, const QByteArray &name, const QByteArray &categories)
    {
        writeFile(m_system.path() + QStringLiteral("/data/applications/") + id,
                  "[Desktop Entry]\nType=Application\nName=" + name + "\nExec=true\nCategories=" + categories + "\n");
    }

    // The user's menu file, then the rebuild a writer asks for. Returns how
    // many databaseChanged the rebuild gave.
    int writeUserMenu(const QByteArray &body)
    {
        writeFile(m_userMenu, s_header + "<Menu>" + body + "</Menu>\n");
        return rebuild();
    }

    // What a writer does after writing: ask KSycoca to check, once its
    // interval has passed (aSecondWriteIsSeenAfterTheInterval); databaseChanged then comes from the
    // event loop, not from within ensureCacheValid().
    static int rebuild()
    {
        QTest::qWait(s_checkInterval);
        QSignalSpy changed(KSycoca::self(), &KSycoca::databaseChanged);
        KSycoca::self()->ensureCacheValid();
        if (changed.isEmpty()) {
            changed.wait(3000);
        }
        return changed.count();
    }

    // Every place KDE's menu has an app in.
    static QStringList placesOf(const QString &storageId)
    {
        QStringList out;
        const auto apps = appsByFolder();
        for (auto it = apps.cbegin(); it != apps.cend(); ++it) {
            if (it.value().contains(storageId)) {
                out << it.key();
            }
        }
        return out;
    }

    // The menu as KDE reads it: folder path -> the app ids in it, in order.
    static QMap<QString, QStringList> appsByFolder()
    {
        QMap<QString, QStringList> out;
        for (const auto &entry : MenuScanner::scan().occurrences) {
            out[entry.folders.value(0)] << entry.storageId;
        }
        return out;
    }

    static QStringList folderPaths()
    {
        QStringList out;
        for (const auto &folder : MenuScanner::scan().folders) {
            out << folder.relPath;
        }
        return out;
    }

    static QString captionOf(const QString &relPath)
    {
        for (const auto &folder : MenuScanner::scan().folders) {
            if (folder.relPath == relPath) {
                return folder.name;
            }
        }
        return {};
    }

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        qputenv("XDG_DATA_DIRS", (m_system.path() + QStringLiteral("/data")).toUtf8());
        qputenv("XDG_CONFIG_DIRS", (m_system.path() + QStringLiteral("/config")).toUtf8());
        qputenv("XDG_MENU_PREFIX", "appgrid-menuspec-");
        qputenv("XDG_CURRENT_DESKTOP", "KDE");
        // The system menu, shaped as plasma-applications.menu: categories by
        // Categories=, a sub-menu, the unallocated apps in a menu of their
        // own, the user's file merged at the end.
        writeFile(m_system.path() + QStringLiteral("/config/menus/appgrid-menuspec-applications.menu"),
                  s_header
                      + "<Menu><Name>Applications</Name><DefaultAppDirs/><DefaultDirectoryDirs/>"
                        "<DefaultLayout><Merge type=\"menus\"/><Merge type=\"files\"/></DefaultLayout>"
                        "<Menu><Name>Lost</Name><Directory>spec-lost.directory</Directory><OnlyUnallocated/>"
                        "<Include><All/></Include></Menu>"
                        "<Menu><Name>Utilities</Name><Directory>spec-utilities.directory</Directory>"
                        "<Include><Category>Utility</Category></Include></Menu>"
                        "<Menu><Name>Games</Name><Directory>spec-games.directory</Directory>"
                        "<Include><And><Category>Game</Category><Not><Category>ArcadeGame</Category></Not></And></Include>"
                        "<Menu><Name>Arcade</Name><Include><Category>ArcadeGame</Category></Include></Menu></Menu>"
                        "<Menu><Name>Graphics</Name><Include><Category>Graphics</Category></Include></Menu>"
                        "<MergeFile>applications-kmenuedit.menu</MergeFile>"
                        "</Menu>\n");
        writeFile(m_system.path() + QStringLiteral("/data/desktop-directories/spec-utilities.directory"),
                  "[Desktop Entry]\nType=Directory\nName=Utilities\nName[de]=Dienstprogramme\nIcon=applications-utilities\n");
        writeFile(m_system.path() + QStringLiteral("/data/desktop-directories/spec-games.directory"),
                  "[Desktop Entry]\nType=Directory\nName=Games\nName[de]=Spiele\n");
        writeFile(m_system.path() + QStringLiteral("/data/desktop-directories/spec-lost.directory"), "[Desktop Entry]\nType=Directory\nName=Lost\n");
        writeApp(QStringLiteral("spec-tool.desktop"), "Tool", "Utility;");
        writeApp(QStringLiteral("spec-calc.desktop"), "Calc", "Utility;");
        writeApp(QStringLiteral("spec-viewer.desktop"), "Viewer", "Graphics;Utility;");
        writeApp(QStringLiteral("spec-paint.desktop"), "Paint", "Graphics;");
        writeApp(QStringLiteral("spec-chess.desktop"), "Chess", "Game;");
        writeApp(QStringLiteral("spec-pac.desktop"), "Pac", "Game;ArcadeGame;");
        writeApp(QStringLiteral("spec-plain.desktop"), "Plain", "X-Nothing;");

        const QString config = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
        const QString data = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
        m_userMenu = config + QStringLiteral("/menus/applications-kmenuedit.menu");
        m_userDirectories = data + QStringLiteral("/desktop-directories");
        QDir(m_userDirectories).removeRecursively();
        QVERIFY(QDir().mkpath(m_userDirectories));
        writeUserMenu({});
    }

    void init()
    {
        // Emptied, not removed: KSycoca watches the folders that exist.
        QDir(m_userDirectories).removeRecursively();
        QVERIFY(QDir().mkpath(m_userDirectories));
        writeUserMenu({});
    }

    void cleanupTestCase()
    {
        QFile::remove(m_userMenu);
        QDir(m_userDirectories).removeRecursively();
        KSycoca::self()->ensureCacheValid();
    }

    // The base the others change: the system menu as KDE reads it.
    void theSystemMenu()
    {
        const auto apps = appsByFolder();
        QVERIFY2(apps.value(QStringLiteral("Utilities/")).contains(QStringLiteral("spec-tool.desktop")), qPrintable(apps.keys().join(u',')));
        QVERIFY(apps.value(QStringLiteral("Games/Arcade/")).contains(QStringLiteral("spec-pac.desktop")));
        QVERIFY(apps.value(QStringLiteral("Lost/")).contains(QStringLiteral("spec-plain.desktop")));
        // An app in two categories is in both.
        QVERIFY(apps.value(QStringLiteral("Utilities/")).contains(QStringLiteral("spec-viewer.desktop")));
        QVERIFY(apps.value(QStringLiteral("Graphics/")).contains(QStringLiteral("spec-viewer.desktop")));
        QCOMPARE(captionOf(QStringLiteral("Utilities/")), QStringLiteral("Dienstprogramme"));
    }

    // The walk gives each group its .directory file's name - a rename's
    // key - and none for a group without one.
    void eachGroupItsDirectoryFile()
    {
        QString utilities = QStringLiteral("unset");
        QString graphics = QStringLiteral("unset");
        for (const auto &folder : MenuScanner::scan().folders) {
            if (folder.relPath == QLatin1String("Utilities/")) {
                utilities = folder.directoryFile;
            } else if (folder.relPath == QLatin1String("Graphics/")) {
                graphics = folder.directoryFile;
            }
        }
        QCOMPARE(utilities, QStringLiteral("spec-utilities.directory"));
        QCOMPARE(graphics, QString());
    }

    // A write is read back by a check after KSycoca's interval, a second
    // one right after it too: a writer checks again once the interval has
    // passed (MenuStore). Not asserted: that a check right away misses it -
    // on a slow machine the interval may be over by then.
    void aSecondWriteIsSeenAfterTheInterval()
    {
        QVERIFY(writeUserMenu("<Menu><Name>Utilities</Name><Exclude><Filename>spec-tool.desktop</Filename></Exclude></Menu>") > 0);
        QVERIFY(!appsByFolder().value(QStringLiteral("Utilities/")).contains(QStringLiteral("spec-tool.desktop")));
        writeFile(m_userMenu, s_header + "<Menu><Menu><Name>Utilities</Name><Exclude><Filename>spec-calc.desktop</Filename></Exclude></Menu></Menu>\n");
        KSycoca::self()->ensureCacheValid();
        QVERIFY(rebuild() > 0);
        const auto utilities = appsByFolder().value(QStringLiteral("Utilities/"));
        QVERIFY2(utilities.contains(QStringLiteral("spec-tool.desktop")) && !utilities.contains(QStringLiteral("spec-calc.desktop")),
                 qPrintable(utilities.join(u',')));
    }

    // Move: Exclude in one menu, Include in another.
    void anAppMoves()
    {
        writeUserMenu(
            "<Menu><Name>Utilities</Name><Exclude><Filename>spec-tool.desktop</Filename></Exclude></Menu>"
            "<Menu><Name>Graphics</Name><Include><Filename>spec-tool.desktop</Filename></Include></Menu>");
        const auto apps = appsByFolder();
        QVERIFY(!apps.value(QStringLiteral("Utilities/")).contains(QStringLiteral("spec-tool.desktop")));
        QVERIFY(apps.value(QStringLiteral("Graphics/")).contains(QStringLiteral("spec-tool.desktop")));
    }

    // An app excluded from its only category leaves the menu: it does not
    // fall into the unallocated menu (it was allocated, then excluded).
    void anAppExcludedEverywhereLeaves()
    {
        writeUserMenu("<Menu><Name>Utilities</Name><Exclude><Filename>spec-calc.desktop</Filename></Exclude></Menu>");
        QCOMPARE(placesOf(QStringLiteral("spec-calc.desktop")), QStringList());
    }

    // A deleted category takes its apps out of the menu with it, its
    // sub-menus too; they do not fall into the unallocated menu.
    void aDeletedCategoryTakesItsApps()
    {
        writeUserMenu("<Menu><Name>Games</Name><Deleted/></Menu>");
        const auto paths = folderPaths();
        QVERIFY2(!paths.contains(QStringLiteral("Games/")), qPrintable(paths.join(u',')));
        QVERIFY(!paths.contains(QStringLiteral("Games/Arcade/")));
        QCOMPARE(placesOf(QStringLiteral("spec-chess.desktop")), QStringList());
        QCOMPARE(placesOf(QStringLiteral("spec-pac.desktop")), QStringList());
    }

    // A rename as kmenuedit writes it (the package's file copied, Name=
    // set, the translations kept) and as AppGrid will (translations
    // dropped), in a German session. A .directory file alone does not make
    // KSycoca rebuild: the menu file is written after it, as kmenuedit
    // saves both.
    void aRenamedCategory()
    {
        writeFile(m_userDirectories + QStringLiteral("/spec-utilities.directory"),
                  "[Desktop Entry]\nType=Directory\nName=Werkzeug\nName[de]=Dienstprogramme\nIcon=applications-utilities\n");
        QCOMPARE(rebuild(), 0);
        QVERIFY(writeUserMenu({}) > 0);
        // kmenuedit's way: the kept translation hides the new name.
        QCOMPARE(captionOf(QStringLiteral("Utilities/")), QStringLiteral("Dienstprogramme"));
        writeFile(m_userDirectories + QStringLiteral("/spec-utilities.directory"), "[Desktop Entry]\nType=Directory\nName=Werkzeug\nIcon=tools\n");
        QVERIFY(writeUserMenu({}) > 0);
        QCOMPARE(captionOf(QStringLiteral("Utilities/")), QStringLiteral("Werkzeug"));
        for (const auto &folder : MenuScanner::scan().folders) {
            if (folder.relPath == QLatin1String("Utilities/")) {
                QCOMPARE(folder.icon, QStringLiteral("tools"));
            }
        }
    }

    // A group moved into another by a <Move> in the root, full paths; what
    // the user's file adds to it moves along.
    void aGroupMoves()
    {
        writeUserMenu(
            "<Menu><Name>Games</Name><Include><Filename>spec-paint.desktop</Filename></Include></Menu>"
            "<Move><Old>Games</Old><New>Utilities/Games</New></Move>"
            "<Menu><Name>Utilities</Name><Menu><Name>Games</Name><NotDeleted/></Menu></Menu>");
        const auto paths = folderPaths();
        QVERIFY2(paths.contains(QStringLiteral("Utilities/Games/")), qPrintable(paths.join(u',')));
        QVERIFY(paths.contains(QStringLiteral("Utilities/Games/Arcade/")));
        QVERIFY(!paths.contains(QStringLiteral("Games/")));
        const auto apps = appsByFolder();
        QVERIFY(apps.value(QStringLiteral("Utilities/Games/")).contains(QStringLiteral("spec-chess.desktop")));
        QVERIFY(apps.value(QStringLiteral("Utilities/Games/")).contains(QStringLiteral("spec-paint.desktop")));
        QCOMPARE(captionOf(QStringLiteral("Utilities/Games/")), QStringLiteral("Spiele"));
    }

    // An edit to a moved group, written at its new path, applies to it:
    // the spec merges the moved menu into the one there.
    void anEditToAMovedGroupLandsAtItsNewPath()
    {
        writeUserMenu(
            "<Move><Old>Games</Old><New>Utilities/Games</New></Move>"
            "<Menu><Name>Utilities</Name><Menu><Name>Games</Name><NotDeleted/>"
            "<Exclude><Filename>spec-chess.desktop</Filename></Exclude>"
            "<Include><Filename>spec-calc.desktop</Filename></Include></Menu></Menu>");
        const auto games = appsByFolder().value(QStringLiteral("Utilities/Games/"));
        QVERIFY2(!games.contains(QStringLiteral("spec-chess.desktop")), qPrintable(games.join(u',')));
        QVERIFY(games.contains(QStringLiteral("spec-calc.desktop")));
    }

    // MenuEdits' files as KDE reads them: a group moved, an app taken out
    // of it, the group moved on and back, an app moved, deleted, restored.
    void theEditsAsKdeReadsThem()
    {
        const auto show = [this](const MenuDocument &document) {
            writeFile(m_userMenu, document.serialize());
            QVERIFY(rebuild() > 0);
        };
        auto moved = MenuEdits::moveGroup(MenuDocument(), QStringLiteral("Games/"), QStringLiteral("Utilities/"), {});
        QVERIFY(moved);
        MenuDocument document = MenuEdits::removeApp(moved->document, QStringLiteral("spec-chess.desktop"), moved->path);
        show(document);
        QVERIFY(folderPaths().contains(QStringLiteral("Utilities/Games/Arcade/")));
        QCOMPARE(placesOf(QStringLiteral("spec-chess.desktop")), QStringList());

        auto onward = MenuEdits::moveGroup(document, moved->path, QStringLiteral("Graphics/"), {});
        QVERIFY(onward);
        show(onward->document);
        QVERIFY2(folderPaths().contains(QStringLiteral("Graphics/Games/Arcade/")), qPrintable(folderPaths().join(u',')));
        QVERIFY(!folderPaths().contains(QStringLiteral("Utilities/Games/")));
        QCOMPARE(placesOf(QStringLiteral("spec-chess.desktop")), QStringList());

        auto back = MenuEdits::moveGroup(onward->document, onward->path, QString(), {});
        QVERIFY(back);
        document = MenuEdits::moveApp(back->document, QStringLiteral("spec-tool.desktop"), QStringLiteral("Utilities/"), QStringLiteral("Games/"));
        show(document);
        QVERIFY(folderPaths().contains(QStringLiteral("Games/Arcade/")));
        QVERIFY(!folderPaths().contains(QStringLiteral("Graphics/Games/")));
        QCOMPARE(placesOf(QStringLiteral("spec-chess.desktop")), QStringList());
        QCOMPARE(placesOf(QStringLiteral("spec-tool.desktop")), QStringList{QStringLiteral("Games/")});

        show(MenuEdits::deleteGroup(document, QStringLiteral("Games/")));
        QVERIFY(!folderPaths().contains(QStringLiteral("Games/")));

        show(MenuEdits::restoreDefault(document, QStringLiteral("Games/")));
        QVERIFY(folderPaths().contains(QStringLiteral("Games/Arcade/")));
        QCOMPARE(placesOf(QStringLiteral("spec-chess.desktop")), QStringList{QStringLiteral("Games/")});
        // The app moved into it is back where it came from.
        QCOMPARE(placesOf(QStringLiteral("spec-tool.desktop")), QStringList{QStringLiteral("Utilities/")});
    }

    // A group moved into a moved group, which then goes back: as KDE reads
    // it, the group inside it went along - no "Games" made again where it
    // was (review 2026-12-20, K2).
    void aGroupInsideAMovedGroupAsKdeReadsIt()
    {
        auto games = MenuEdits::moveGroup(MenuDocument(), QStringLiteral("Games/"), QStringLiteral("Utilities/"), {});
        QVERIFY(games);
        auto graphics = MenuEdits::moveGroup(games->document, QStringLiteral("Graphics/"), games->path, {});
        QVERIFY(graphics);
        auto back = MenuEdits::moveGroup(graphics->document, games->path, QString(), {});
        QVERIFY(back);
        writeFile(m_userMenu, back->document.serialize());
        QVERIFY(rebuild() > 0);
        const auto paths = folderPaths();
        QVERIFY2(paths.contains(QStringLiteral("Games/Graphics/")), qPrintable(paths.join(u',')));
        QVERIFY2(!paths.contains(QStringLiteral("Utilities/Games/")), qPrintable(paths.join(u',')));
        QVERIFY(appsByFolder().value(QStringLiteral("Games/Graphics/")).contains(QStringLiteral("spec-viewer.desktop")));
    }

    // MenuStore's writes are seen by KSycoca on their own: AppGrid reads
    // the menu only when databaseChanged says so, so the test waits for the
    // signal and does not read meanwhile (a read makes KSycoca check too).
    // Two edits within KSycoca's interval: the store rebuilds once more
    // after the first round, and says databaseChanged once, with both.
    void theStoreIsSeenOnItsOwn()
    {
        MenuStore store;
        QCOMPARE(store.menuFile(), m_userMenu);
        QTest::qWait(s_checkInterval);
        QSignalSpy changed(KSycoca::self(), &KSycoca::databaseChanged);
        QVERIFY(store.edit([](MenuDocument document) {
            return std::optional(MenuEdits::removeApp(std::move(document), QStringLiteral("spec-tool.desktop"), QStringLiteral("Utilities/")));
        }));
        QVERIFY(store.edit([](MenuDocument document) {
            return std::optional(MenuEdits::removeApp(std::move(document), QStringLiteral("spec-calc.desktop"), QStringLiteral("Utilities/")));
        }));
        QTRY_VERIFY_WITH_TIMEOUT(!changed.isEmpty(), 8000);
        const auto utilities = appsByFolder().value(QStringLiteral("Utilities/"));
        QVERIFY2(!utilities.contains(QStringLiteral("spec-tool.desktop")) && !utilities.contains(QStringLiteral("spec-calc.desktop")),
                 qPrintable(utilities.join(u',')));
    }

    // A rename alone - a .directory file KSycoca does not watch - is seen:
    // the store writes the menu file after it.
    void theStoresRenameIsSeen()
    {
        MenuStore store;
        QTest::qWait(s_checkInterval);
        QSignalSpy changed(KSycoca::self(), &KSycoca::databaseChanged);
        QVERIFY(store.setGroupLook(QStringLiteral("Utilities/"), QStringLiteral("spec-utilities.directory"), QStringLiteral("Werkzeug"), std::nullopt));
        QTRY_VERIFY_WITH_TIMEOUT(!changed.isEmpty(), 6000);
        QCOMPARE(captionOf(QStringLiteral("Utilities/")), QStringLiteral("Werkzeug"));

        QTest::qWait(s_checkInterval);
        changed.clear();
        QVERIFY(store.setGroupLook(QStringLiteral("Graphics/"), QString(), QStringLiteral("Bilder"), QStringLiteral("image")));
        QTRY_VERIFY_WITH_TIMEOUT(!changed.isEmpty(), 6000);
        QCOMPARE(captionOf(QStringLiteral("Graphics/")), QStringLiteral("Bilder"));
    }

    // A restore as KDE reads it: renamed and an app taken out, then the
    // state from before - the German name and the app back.
    void aRestoreAsKdeReadsIt()
    {
        MenuStore store;
        QDir(store.statesFolder()).removeRecursively();
        QVERIFY(store.saveFirstState());
        const QString first = store.savedStates().constFirst().id;
        QTest::qWait(s_checkInterval);
        QVERIFY(store.setGroupLook(QStringLiteral("Utilities/"), QStringLiteral("spec-utilities.directory"), QStringLiteral("Werkzeug"), std::nullopt));
        QVERIFY(store.edit([](MenuDocument document) {
            return std::optional(MenuEdits::removeApp(std::move(document), QStringLiteral("spec-tool.desktop"), QStringLiteral("Utilities/")));
        }));
        QTRY_COMPARE_WITH_TIMEOUT(captionOf(QStringLiteral("Utilities/")), QStringLiteral("Werkzeug"), 8000);

        QTest::qWait(s_checkInterval);
        QSignalSpy changed(KSycoca::self(), &KSycoca::databaseChanged);
        QVERIFY(store.restoreState(first));
        QTRY_VERIFY_WITH_TIMEOUT(!changed.isEmpty(), 8000);
        QCOMPARE(captionOf(QStringLiteral("Utilities/")), QStringLiteral("Dienstprogramme"));
        QVERIFY(appsByFolder().value(QStringLiteral("Utilities/")).contains(QStringLiteral("spec-tool.desktop")));
        QDir(store.statesFolder()).removeRecursively();
    }

    // A restore to before there was a menu file of the user's (as before
    // AppGrid's first change): the file goes, and KDE reads the menu
    // without it.
    void aRestoreToNoMenuFileAsKdeReadsIt()
    {
        QFile::remove(m_userMenu);
        QTest::qWait(s_checkInterval);
        KSycoca::self()->ensureCacheValid();
        MenuStore store;
        QDir(store.statesFolder()).removeRecursively();
        QVERIFY(store.saveFirstState());
        const QString first = store.savedStates().constFirst().id;
        QVERIFY(store.edit([](MenuDocument document) {
            return std::optional(MenuEdits::removeApp(std::move(document), QStringLiteral("spec-tool.desktop"), QStringLiteral("Utilities/")));
        }));
        QTRY_VERIFY_WITH_TIMEOUT(!appsByFolder().value(QStringLiteral("Utilities/")).contains(QStringLiteral("spec-tool.desktop")), 8000);

        QTest::qWait(s_checkInterval);
        QSignalSpy rebuilt(&store, &MenuStore::rebuilt);
        QVERIFY(store.restoreState(first));
        QVERIFY(!QFileInfo::exists(m_userMenu));
        QTRY_VERIFY_WITH_TIMEOUT(!rebuilt.isEmpty(), 8000);
        QVERIFY(appsByFolder().value(QStringLiteral("Utilities/")).contains(QStringLiteral("spec-tool.desktop")));
        QDir(store.statesFolder()).removeRecursively();
    }

    // A restore reaches the app model though KSycoca says nothing:
    // databaseChanged comes from KDirWatch ~500 ms after the new file, and
    // not at all when a read opened it in between (seen live: a restore
    // showed only once AppGrid started again). Here it is not listened to
    // at all, which stands for its loss; the store's rebuilt() brings the
    // restore - only once - and tells the process's other stores (other
    // launchers' applets) too.
    void aRestoreReachesTheAppsThoughKSycocaSaysNothing()
    {
        AppModel apps;
        QVERIFY(QMetaObject::invokeMethod(&apps, "reload"));
        QVERIFY(disconnect(KSycoca::self(), nullptr, &apps, nullptr));
        MenuStore store;
        connect(&store, &MenuStore::rebuilt, &apps, &AppModel::reloadIfStale);
        const MenuStore another;
        const auto inUtilities = [&apps]() {
            const auto &all = apps.occurrences();
            return std::any_of(all.cbegin(), all.cend(), [](const AppEntry &app) {
                return app.storageId == QLatin1String("spec-tool.desktop") && app.folders.contains(QLatin1String("Utilities/"));
            });
        };
        QVERIFY(inUtilities());
        QDir(store.statesFolder()).removeRecursively();
        QVERIFY(store.saveFirstState());
        const QString first = store.savedStates().constFirst().id;
        QTest::qWait(s_checkInterval);
        QVERIFY(store.edit([](MenuDocument document) {
            return std::optional(MenuEdits::removeApp(std::move(document), QStringLiteral("spec-tool.desktop"), QStringLiteral("Utilities/")));
        }));
        QTRY_VERIFY_WITH_TIMEOUT(!inUtilities(), 8000);

        QTest::qWait(s_checkInterval);
        QSignalSpy reset(&apps, &QAbstractItemModel::modelReset);
        QSignalSpy rebuilt(&store, &MenuStore::rebuilt);
        QSignalSpy anotherRebuilt(&another, &MenuStore::rebuilt);
        QVERIFY(store.restoreState(first));
        QTRY_VERIFY_WITH_TIMEOUT(inUtilities(), 8000);
        QCOMPARE(rebuilt.count(), 1);
        QCOMPARE(anotherRebuilt.count(), 1);
        // The same database again: nothing read.
        apps.reloadIfStale();
        QCOMPARE(reset.count(), 1);
        QDir(store.statesFolder()).removeRecursively();
    }

    // Many quick edits, as a user drags one app after another: moves and
    // reorders every 150-400 ms, over several of KSycoca's intervals. Each
    // edit is shown at once; no menu KSycoca reads back meanwhile is behind
    // what was shown (KSycoca rebuilds a read that finds newer files), and
    // the end is the menu shown last, as KDE reads it.
    void manyQuickEditsAsKdeReadsThem()
    {
        AppModel apps;
        MenuStore store;
        MenuTreeModel model;
        model.setStore(&store);
        model.setAllowEditing(true);
        QVERIFY(QMetaObject::invokeMethod(&apps, "reload"));
        QTest::qWait(s_checkInterval);
        model.setTree(MenuTreeSource::fromScan(apps.menuFolders(), apps.occurrences()));
        const QString utilities = QStringLiteral("Utilities/");
        const QString graphics = QStringLiteral("Graphics/");
        const auto shownNow = [&]() {
            return QStringList{model.folderAppIds(utilities).join(u','), model.folderAppIds(graphics).join(u',')};
        };
        QStringList shown = shownNow();
        QStringList behind;
        connect(&apps, &QAbstractItemModel::modelReset, &model, [&]() {
            model.setTree(MenuTreeSource::fromScan(apps.menuFolders(), apps.occurrences()));
            if (shownNow() != shown) {
                behind << shownNow().join(u'|') + QStringLiteral(" shown ") + shown.join(u'|');
            }
        });
        connect(&store, &MenuStore::rebuilt, &apps, &AppModel::reloadIfStale);

        const QString calc = QStringLiteral("spec-calc.desktop");
        const QString tool = QStringLiteral("spec-tool.desktop");
        const QString viewer = QStringLiteral("spec-viewer.desktop");
        const QString paint = QStringLiteral("spec-paint.desktop");
        const QList<int> pauses{150, 400, 250, 150, 300, 400, 150, 250, 350, 200, 150, 400, 300, 150, 250, 400, 200, 150};
        for (int i = 0; i < pauses.size(); ++i) {
            const bool calcInUtilities = model.folderAppIds(utilities).contains(calc);
            switch (i % 3) {
            case 0:
                QVERIFY(calcInUtilities ? model.moveApps({calc}, utilities, graphics) : model.moveApps({calc}, graphics, utilities));
                break;
            case 1: {
                QStringList order = model.folderAppIds(utilities);
                std::reverse(order.begin(), order.end());
                QVERIFY(model.placeApps(utilities, order));
                break;
            }
            default: {
                QStringList order = model.folderAppIds(graphics);
                std::rotate(order.begin(), order.begin() + 1, order.end());
                QVERIFY(model.placeApps(graphics, order));
                break;
            }
            }
            shown = shownNow();
            QTest::qWait(pauses.at(i));
        }
        QTRY_COMPARE_WITH_TIMEOUT((QStringList{appsByFolder().value(utilities).join(u','), appsByFolder().value(graphics).join(u',')}), shown, 10000);
        QTest::qWait(3 * s_checkInterval);
        QCOMPARE(shownNow(), shown);
        QVERIFY2(behind.isEmpty(), qPrintable(behind.join(QStringLiteral("; "))));
        QDir(store.statesFolder()).removeRecursively();
    }

    // A group made through the model, as KDE reads it: under its name, with
    // the app moved in; then renamed.
    void aModelsGroupAsKdeReadsIt()
    {
        MenuStore store;
        MenuTreeModel model;
        const auto scan = MenuScanner::scan();
        model.setTree(MenuTreeSource::fromScan(scan.folders, scan.occurrences));
        model.setStore(&store);
        model.setAllowEditing(true);
        QTest::qWait(s_checkInterval);
        // Not KSycoca's databaseChanged: a read in its window loses it.
        QSignalSpy changed(&store, &MenuStore::rebuilt);
        const QString path = model.createGroup(QStringLiteral("Utilities/"), QStringLiteral("Werkbank"), {QStringLiteral("spec-tool.desktop")});
        QCOMPARE(path, QStringLiteral("Utilities/Werkbank/"));
        QTRY_VERIFY_WITH_TIMEOUT(!changed.isEmpty(), 8000);
        QCOMPARE(captionOf(path), QStringLiteral("Werkbank"));
        QCOMPARE(placesOf(QStringLiteral("spec-tool.desktop")), QStringList{path});

        QTest::qWait(s_checkInterval);
        changed.clear();
        QVERIFY(model.editGroup(path, QStringLiteral("Bank"), QString()));
        QTRY_VERIFY_WITH_TIMEOUT(!changed.isEmpty(), 8000);
        QCOMPARE(captionOf(path), QStringLiteral("Bank"));
        QDir(store.statesFolder()).removeRecursively();
    }

    // The menu of the unallocated apps (<OnlyUnallocated/>, Plasma's "Lost &
    // Found"): an app moved in leaves the menu - it stays allocated where it
    // was, and is excluded there - and one copied in does not come. So
    // MenuStore names it, and nothing moves or copies an app into it.
    void noAppGoesIntoTheUnallocatedMenu()
    {
        QCOMPARE(MenuStore().unallocatedMenus(), QSet<QString>{QStringLiteral("Lost/")});
        writeFile(m_userMenu,
                  MenuEdits::moveApp(MenuDocument(), QStringLiteral("spec-tool.desktop"), QStringLiteral("Utilities/"), QStringLiteral("Lost/")).serialize());
        QVERIFY(rebuild() > 0);
        QCOMPARE(placesOf(QStringLiteral("spec-tool.desktop")), QStringList());
        writeFile(m_userMenu, MenuEdits::copyApp(MenuDocument(), QStringLiteral("spec-calc.desktop"), QStringLiteral("Lost/")).serialize());
        QVERIFY(rebuild() > 0);
        QCOMPARE(placesOf(QStringLiteral("spec-calc.desktop")), QStringList{QStringLiteral("Utilities/")});
    }

    // No <Layout> of its own: groups first, then apps, each by name; a
    // <Layout> orders; removing it sorts again.
    void theOrder()
    {
        writeFile(m_userDirectories + QStringLiteral("/spec-new.directory"), "[Desktop Entry]\nType=Directory\nName=Aaa Group\n");
        writeUserMenu(
            "<Menu><Name>Utilities</Name>"
            "<Menu><Name>New</Name><Directory>spec-new.directory</Directory>"
            "<Include><Filename>spec-paint.desktop</Filename></Include></Menu></Menu>");
        QStringList order;
        for (const auto &entry : MenuScanner::scan().occurrences) {
            if (entry.folders.value(0) == QLatin1String("Utilities/")) {
                order << entry.storageId;
            }
        }
        QCOMPARE(order, (QStringList{QStringLiteral("spec-calc.desktop"), QStringLiteral("spec-tool.desktop"), QStringLiteral("spec-viewer.desktop")}));
        writeUserMenu(
            "<Menu><Name>Utilities</Name>"
            "<Menu><Name>New</Name><Directory>spec-new.directory</Directory>"
            "<Include><Filename>spec-paint.desktop</Filename></Include></Menu>"
            "<Layout><Merge type=\"menus\"/><Menuname>New</Menuname><Merge type=\"files\"/>"
            "<Filename>spec-viewer.desktop</Filename><Filename>spec-tool.desktop</Filename></Layout></Menu>");
        order.clear();
        for (const auto &entry : MenuScanner::scan().occurrences) {
            if (entry.folders.value(0) == QLatin1String("Utilities/")) {
                order << entry.storageId;
            }
        }
        QCOMPARE(order.value(0), QStringLiteral("spec-calc.desktop")); // not in the layout: merged first
        QCOMPARE(order.mid(1), (QStringList{QStringLiteral("spec-viewer.desktop"), QStringLiteral("spec-tool.desktop")}));
    }
};

QTEST_GUILESS_MAIN(TestMenuSpec)

#include "test_menuspec.moc"
