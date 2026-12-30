/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    MenuStore: the user's menu file read fresh and written whole - a new
    or empty one started, a broken one never written over - and the
    groups' .directory files copied, renamed, given an icon or made, with
    the menu file written after them. In QStandardPaths' test mode: never
    the user's own menu. What KSycoca then reads is test_menuspec's.
*/

#include "menu/menuedits.h"
#include "menu/menustore.h"

#include <QDir>
#include <QFile>
#include <QSaveFile>
#include <QScopeGuard>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

class TestMenuStore : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_system;

    static void writeFile(const QString &path, const QByteArray &content)
    {
        QVERIFY(QDir().mkpath(QFileInfo(path).path()));
        QSaveFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(content);
        QVERIFY(file.commit());
    }

    static QByteArray readFile(const QString &path)
    {
        QFile file(path);
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    }

    static MenuStore::Change include(const QString &appId, const QString &path)
    {
        return [appId, path](MenuDocument document) {
            return std::optional(MenuEdits::copyApp(std::move(document), appId, path));
        };
    }

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        qputenv("XDG_DATA_DIRS", (m_system.path() + QStringLiteral("/data")).toUtf8());
        // The system menu names the package's .directory, as
        // plasma-applications.menu names its categories'.
        qputenv("XDG_CONFIG_DIRS", (m_system.path() + QStringLiteral("/config")).toUtf8());
        // Its own: not the session's (plasma-).
        qputenv("XDG_MENU_PREFIX", "appgrid-menustore-");
        writeFile(m_system.path() + QStringLiteral("/config/menus/appgrid-menustore-applications.menu"),
                  "<Menu><Name>Applications</Name><Menu><Name>Utilities</Name><Directory>pkg-utilities.directory</Directory></Menu>"
                  "<Menu><Name>Lost</Name><OnlyUnallocated/></Menu></Menu>");
        // A package's .directory, translated, and one taken by a name.
        writeFile(
            m_system.path() + QStringLiteral("/data/desktop-directories/pkg-utilities.directory"),
            "[Desktop Entry]\nType=Directory\nName=Utilities\nName[de]=Dienstprogramme\nComment=Tools\nComment[de]=Werkzeuge\nIcon=applications-utilities\n");
        writeFile(m_system.path() + QStringLiteral("/data/desktop-directories/Tools.directory"), "[Desktop Entry]\nType=Directory\nName=Tools\n");
    }

    void init()
    {
        const MenuStore store;
        QFile::remove(store.menuFile());
        QDir(store.directoriesFolder()).removeRecursively();
        QDir(store.statesFolder()).removeRecursively();
        QFile::remove(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/menus/applications-merged/wine.menu"));
    }

    void cleanupTestCase()
    {
        init();
    }

    void aFirstEditStartsTheFile()
    {
        MenuStore store;
        QVERIFY(!QFile::exists(store.menuFile()));
        QVERIFY(store.edit(include(QStringLiteral("a.desktop"), QStringLiteral("Games/"))));
        const auto written = MenuDocument::parse(readFile(store.menuFile()));
        QVERIFY(written);
        QVERIFY(readFile(store.menuFile()).startsWith("<!DOCTYPE Menu"));
        QCOMPARE(MenuDocument::childText(written->menu(QStringLiteral("Games/")).firstChildElement(QStringLiteral("Include")), QStringLiteral("Filename")),
                 QStringLiteral("a.desktop"));
        // The next edit reads it fresh: both are there.
        QVERIFY(store.edit(include(QStringLiteral("b.desktop"), QStringLiteral("Office/"))));
        const auto again = MenuDocument::parse(readFile(store.menuFile()));
        QVERIFY(!again->menu(QStringLiteral("Games/")).isNull());
        QVERIFY(!again->menu(QStringLiteral("Office/")).isNull());
    }

    // An empty file (a tool truncated it) is a new one, not a broken one:
    // otherwise no edit could ever be made.
    void anEmptyFileIsANewOne()
    {
        MenuStore store;
        writeFile(store.menuFile(), "  \n");
        QVERIFY(store.edit(include(QStringLiteral("a.desktop"), QStringLiteral("Games/"))));
        QVERIFY(MenuDocument::parse(readFile(store.menuFile())));
    }

    void aBrokenFileIsNeverWrittenOver()
    {
        MenuStore store;
        writeFile(store.menuFile(), "<Menu><Name>Games</Menu>");
        QVERIFY(!store.edit(include(QStringLiteral("a.desktop"), QStringLiteral("Games/"))));
        QCOMPARE(readFile(store.menuFile()), QByteArray("<Menu><Name>Games</Menu>"));
    }

    void aChangeThatGivesNothingWritesNothing()
    {
        MenuStore store;
        writeFile(store.menuFile(), "<Menu/>");
        QVERIFY(!store.edit([](const MenuDocument &) {
            return std::optional<MenuDocument>();
        }));
        QCOMPARE(readFile(store.menuFile()), QByteArray("<Menu/>"));
        // Nor a state used up for it.
        QVERIFY(store.savedStates().isEmpty());
    }

    // The menu file cannot be written (its folder read-only): a name or an
    // icon written to the .directory before it is taken back, and a
    // restore puts back the copy it removed - no half an edit on disk that
    // KSycoca is never told of.
    void aFailedMenuWriteTakesTheDirectoryBack()
    {
        MenuStore store;
        writeFile(store.menuFile(), "<Menu><Name>Applications</Name></Menu>");
        QVERIFY(store.setGroupLook(QStringLiteral("Utilities/"), QStringLiteral("pkg-utilities.directory"), QStringLiteral("Werkzeug"), std::nullopt));
        const QString copy = store.directoriesFolder() + QStringLiteral("/pkg-utilities.directory");
        const QByteArray renamed = readFile(copy);
        const QString menus = QFileInfo(store.menuFile()).absolutePath();
        QVERIFY(QFile::setPermissions(menus, QFileDevice::ReadOwner | QFileDevice::ExeOwner));
        const auto writable = qScopeGuard([&menus] {
            QFile::setPermissions(menus, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
        });
        // Root writes into a read-only folder all the same (the CI's
        // container runs as root): no failed write to take back there.
        if (QFile probe(menus + QStringLiteral("/probe")); probe.open(QIODevice::WriteOnly)) {
            probe.remove();
            QSKIP("the folder's permissions are not enforced (root): the menu write cannot be made to fail");
        }
        QVERIFY(!store.setGroupLook(QStringLiteral("Utilities/"), QStringLiteral("pkg-utilities.directory"), QStringLiteral("Tools"), std::nullopt));
        QCOMPARE(readFile(copy), renamed);
        QVERIFY(!store.setGroupLook(QStringLiteral("Games/"), QString(), QStringLiteral("Spiele"), std::nullopt));
        QVERIFY(!QFile::exists(store.directoriesFolder() + QStringLiteral("/Spiele.directory")));
        QVERIFY(!store.restoreGroup(QStringLiteral("Utilities/"), QStringLiteral("pkg-utilities.directory")));
        QCOMPARE(readFile(copy), renamed);
    }

    // Renamed: the translations of the name go (they would show instead),
    // the rest - the comment's included - stays.
    void theTextOfARename()
    {
        const QByteArray package =
            "[Desktop Entry]\nType=Directory\nName=Utilities\nName[de]=Dienstprogramme\nName[fr] = Utilitaires\nComment[de]=Werkzeuge\nIcon=old\n";
        QCOMPARE(MenuStore::directoryText(package, QStringLiteral("Werkzeug"), std::nullopt),
                 QByteArray("[Desktop Entry]\nType=Directory\nName=Werkzeug\nComment[de]=Werkzeuge\nIcon=old\n"));
        // An icon alone keeps the translated names.
        QCOMPARE(MenuStore::directoryText(package, std::nullopt, QStringLiteral("tools")),
                 QByteArray(
                     "[Desktop Entry]\nType=Directory\nName=Utilities\nName[de]=Dienstprogramme\nName[fr] = Utilitaires\nComment[de]=Werkzeuge\nIcon=tools\n"));
        // Missing keys go into the group; no file at all becomes one.
        QCOMPARE(MenuStore::directoryText("[Desktop Entry]\nType=Directory\n", QStringLiteral("A"), QStringLiteral("b")),
                 QByteArray("[Desktop Entry]\nIcon=b\nName=A\nType=Directory\n"));
        QCOMPARE(MenuStore::directoryText(QByteArray(), QStringLiteral("Two\nLines"), std::nullopt),
                 QByteArray("[Desktop Entry]\nName=Two Lines\nType=Directory\n"));
        // A backslash starts an escape in a .desktop file; a header ending in
        // '\r' is still the header.
        QCOMPARE(MenuStore::directoryText(QByteArray(), QStringLiteral("A\\B"), std::nullopt), QByteArray("[Desktop Entry]\nName=A\\\\B\nType=Directory\n"));
        QCOMPARE(MenuStore::directoryText("[Desktop Entry]\r\nName=Old\r\n", QStringLiteral("New"), std::nullopt), QByteArray("[Desktop Entry]\r\nName=New\n"));
        // A new icon: its translations go too (they would show instead).
        QCOMPARE(MenuStore::directoryText("[Desktop Entry]\nIcon=old\nIcon[de]=alt\nName=N\n", std::nullopt, QStringLiteral("new")),
                 QByteArray("[Desktop Entry]\nIcon=new\nName=N\n"));
        // Another group before or after it keeps its own Name and Icon.
        QCOMPARE(MenuStore::directoryText("[X-Other]\nName=Other\nName[de]=Andere\nIcon=o\n[Desktop Entry]\nName=Old\nName[de]=Alt\n[X-Last]\nName=Last\n",
                                          QStringLiteral("New"),
                                          QStringLiteral("n")),
                 QByteArray("[X-Other]\nName=Other\nName[de]=Andere\nIcon=o\n[Desktop Entry]\nIcon=n\nName=New\n[X-Last]\nName=Last\n"));
    }

    // The package's file copied to the user's folder, renamed there; the
    // package's untouched; the menu file written after it (KSycoca sees
    // only that).
    void aGroupIsRenamed()
    {
        MenuStore store;
        QVERIFY(store.setGroupLook(QStringLiteral("Utilities/"), QStringLiteral("pkg-utilities.directory"), QStringLiteral("Werkzeug"), std::nullopt));
        const QByteArray copy = readFile(store.directoriesFolder() + QStringLiteral("/pkg-utilities.directory"));
        QVERIFY2(copy.contains("\nName=Werkzeug\n") && !copy.contains("Name[de]") && copy.contains("Comment[de]=Werkzeuge"), copy.constData());
        QVERIFY(readFile(m_system.path() + QStringLiteral("/data/desktop-directories/pkg-utilities.directory")).contains("Name[de]=Dienstprogramme"));
        QVERIFY(QFile::exists(store.menuFile()));
        // Then an icon: the user's copy is changed, its name kept.
        QVERIFY(store.setGroupLook(QStringLiteral("Utilities/"), QStringLiteral("pkg-utilities.directory"), std::nullopt, QStringLiteral("tools")));
        const QByteArray again = readFile(store.directoriesFolder() + QStringLiteral("/pkg-utilities.directory"));
        QVERIFY2(again.contains("\nName=Werkzeug\n") && again.contains("\nIcon=tools\n"), again.constData());
    }

    // A broken menu file stops a rename before the .directory is written:
    // no name KDE would see only at some later edit.
    void aBrokenFileStopsARename()
    {
        MenuStore store;
        writeFile(store.menuFile(), "<Menu><Name>Games</Menu>");
        QVERIFY(!store.setGroupLook(QStringLiteral("Utilities/"), QStringLiteral("pkg-utilities.directory"), QStringLiteral("Werkzeug"), std::nullopt));
        QVERIFY(!QFile::exists(store.directoriesFolder() + QStringLiteral("/pkg-utilities.directory")));
        QVERIFY(!store.setGroupLook(QStringLiteral("Games/"), QString(), QStringLiteral("Spiele"), std::nullopt));
        QVERIFY(QDir(store.directoriesFolder()).isEmpty());
    }

    // A group without a .directory gets one of its own, named after it.
    void aGroupWithoutAFileGetsOne()
    {
        MenuStore store;
        QVERIFY(store.setGroupLook(QStringLiteral("Games/Tools/"), QString(), std::nullopt, QStringLiteral("tools")));
        const auto written = MenuDocument::parse(readFile(store.menuFile()));
        QVERIFY(written);
        // "Tools.directory" is a package's: the next free name.
        QCOMPARE(MenuDocument::childText(written->menu(QStringLiteral("Games/Tools/")), QStringLiteral("Directory")), QStringLiteral("Tools-2.directory"));
        QVERIFY(readFile(store.directoriesFolder() + QStringLiteral("/Tools-2.directory")).contains("\nIcon=tools\n"));
    }

    void aNewDirectoryFile()
    {
        MenuStore store;
        QCOMPARE(store.writeNewDirectory(QStringLiteral("Retro/80s"), QStringLiteral("joystick")), QStringLiteral("Retro-80s.directory"));
        QCOMPARE(store.writeNewDirectory(QStringLiteral("Retro/80s"), QString()), QStringLiteral("Retro-80s-2.directory"));
        const QByteArray text = readFile(store.directoriesFolder() + QStringLiteral("/Retro-80s.directory"));
        QVERIFY2(text.contains("\nName=Retro/80s\n") && text.contains("\nIcon=joystick\n") && text.contains("Type=Directory"), text.constData());
        QVERIFY(!readFile(store.directoriesFolder() + QStringLiteral("/Retro-80s-2.directory")).contains("Icon="));
    }

    // Saved once, before anything changes, and never replaced.
    void theFirstStateIsKept()
    {
        MenuStore store;
        writeFile(store.menuFile(), "<Menu><!-- before AppGrid --></Menu>");
        QVERIFY(store.saveFirstState());
        QVERIFY(store.edit(include(QStringLiteral("a.desktop"), QStringLiteral("Games/"))));
        QVERIFY(store.saveFirstState());
        const auto states = store.savedStates();
        QCOMPARE(std::count_if(states.cbegin(),
                               states.cend(),
                               [](const MenuStore::SavedState &state) {
                                   return state.first;
                               }),
                 1);
        QVERIFY(states.constLast().first);
        QCOMPARE(readFile(store.statesFolder() + QLatin1Char('/') + states.constLast().id + QStringLiteral("/applications-kmenuedit.menu")),
                 QByteArray("<Menu><!-- before AppGrid --></Menu>"));
    }

    // Before an edit a state, but the edits of a sitting share one: until
    // the launcher closes (endEditPhase) or two minutes pass with no edit.
    void anEditSavesAState()
    {
        MenuStore store;
        QVERIFY(store.savedStates().isEmpty());
        QVERIFY(store.edit(include(QStringLiteral("a.desktop"), QStringLiteral("Games/"))));
        QCOMPARE(store.savedStates().size(), 1);
        // The first edit ever saves the first state, kept for good.
        QVERIFY(store.savedStates().constFirst().first);
        QVERIFY(QFileInfo::exists(store.statesFolder() + QLatin1Char('/') + store.savedStates().constFirst().id + QStringLiteral("/no-menu-file")));
        QVERIFY(store.edit(include(QStringLiteral("b.desktop"), QStringLiteral("Games/"))));
        QVERIFY(store.setGroupLook(QStringLiteral("Utilities/"), QStringLiteral("pkg-utilities.directory"), QStringLiteral("Werkzeug"), std::nullopt));
        QCOMPARE(store.savedStates().size(), 1);

        // The launcher closed: the next edit saves the menu before it.
        store.endEditPhase();
        QVERIFY(store.edit(include(QStringLiteral("c.desktop"), QStringLiteral("Games/"))));
        QCOMPARE(store.savedStates().size(), 2);
        QVERIFY(readFile(store.statesFolder() + QLatin1Char('/') + store.savedStates().constFirst().id + QStringLiteral("/applications-kmenuedit.menu"))
                    .contains("b.desktop"));
        QVERIFY(store.edit(include(QStringLiteral("d.desktop"), QStringLiteral("Games/"))));
        QCOMPARE(store.savedStates().size(), 2);

        // The last edit long enough ago: the sitting is over too.
        QFile mark(store.statesFolder() + QStringLiteral("/edit-phase"));
        QVERIFY(mark.open(QIODevice::ReadWrite));
        QVERIFY(mark.setFileTime(QDateTime::currentDateTimeUtc().addMSecs(-MenuStore::kEditPhaseIdleMs - 1000), QFileDevice::FileModificationTime));
        mark.close();
        QVERIFY(store.edit(include(QStringLiteral("e.desktop"), QStringLiteral("Games/"))));
        QCOMPARE(store.savedStates().size(), 3);
        // A mark "from the future" (the clock set back) ends it as well.
        QVERIFY(mark.open(QIODevice::ReadWrite));
        QVERIFY(mark.setFileTime(QDateTime::currentDateTimeUtc().addSecs(3600), QFileDevice::FileModificationTime));
        mark.close();
        QVERIFY(store.edit(include(QStringLiteral("f.desktop"), QStringLiteral("Games/"))));
        QCOMPARE(store.savedStates().size(), 4);
    }

    // A state "from the future" (the clock was set back) is no first state:
    // the first edit still saves one.
    void aClockSetBack()
    {
        MenuStore store;
        QVERIFY(QDir().mkpath(store.statesFolder() + QStringLiteral("/29991231-235959-999/desktop-directories")));
        QVERIFY(store.edit(include(QStringLiteral("a.desktop"), QStringLiteral("Games/"))));
        QCOMPARE(store.savedStates().size(), 2);
    }

    // Twenty kept, newest first; the first state besides them.
    void theOldestGo()
    {
        MenuStore store;
        QVERIFY(store.saveFirstState());
        for (int i = 0; i < MenuStore::kKeptStates + 5; ++i) {
            writeFile(store.menuFile(), "<Menu><!-- " + QByteArray::number(i) + " --></Menu>");
            QVERIFY(store.saveState());
        }
        const auto states = store.savedStates();
        QCOMPARE(states.size(), MenuStore::kKeptStates + 1);
        QVERIFY(states.constLast().first);
        for (int i = 1; i < MenuStore::kKeptStates; ++i) {
            QVERIFY(states.at(i - 1).when >= states.at(i).when);
        }
        QVERIFY(!QDir(store.statesFolder()).entryList({QStringLiteral("*.part")}, QDir::Dirs).size());
        // One left half written by an AppGrid that ended mid-save: gone
        // with the next state.
        QVERIFY(QDir().mkpath(store.statesFolder() + QStringLiteral("/20261220-010101-001.part/desktop-directories")));
        writeFile(store.menuFile(), "<Menu><!-- last --></Menu>");
        QVERIFY(store.saveState());
        QVERIFY(QDir(store.statesFolder()).entryList({QStringLiteral("*.part")}, QDir::Dirs).isEmpty());
    }

    // Back as it was: the menu file, the renamed group's name; what was
    // made since goes - a rename's copy, a group's file no menu names -
    // and Wine's own .directory, named by its merged menu, stays. The menu
    // as it was before the restore is saved first.
    void aStateIsRestored()
    {
        MenuStore store;
        QVERIFY(store.saveFirstState());
        const QString first = store.savedStates().constFirst().id;
        QVERIFY(store.edit(include(QStringLiteral("a.desktop"), QStringLiteral("Games/"))));
        QVERIFY(store.setGroupLook(QStringLiteral("Utilities/"), QStringLiteral("pkg-utilities.directory"), QStringLiteral("Werkzeug"), std::nullopt));
        const QString mine = store.writeNewDirectory(QStringLiteral("Mine"), QString());
        writeFile(store.directoriesFolder() + QStringLiteral("/wine-Programs.directory"), "[Desktop Entry]\nType=Directory\nName=Programs\n");
        writeFile(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/menus/applications-merged/wine.menu"),
                  "<Menu><Name>Applications</Name><Menu><Name>wine-Programs</Name><Directory>wine-Programs.directory</Directory></Menu></Menu>");
        const int before = store.savedStates().size();

        QVERIFY(store.restoreState(first));
        QVERIFY(!QFile::exists(store.menuFile()));
        QVERIFY(!QFile::exists(store.directoriesFolder() + QStringLiteral("/pkg-utilities.directory")));
        QVERIFY(!QFile::exists(store.directoriesFolder() + QLatin1Char('/') + mine));
        QVERIFY(QFile::exists(store.directoriesFolder() + QStringLiteral("/wine-Programs.directory")));
        QCOMPARE(store.savedStates().size(), before + 1);

        // Undone the same way: the state saved by the restore brings it back.
        QVERIFY(store.restoreState(store.savedStates().constFirst().id));
        QVERIFY(readFile(store.menuFile()).contains("a.desktop"));
        QVERIFY(readFile(store.directoriesFolder() + QStringLiteral("/pkg-utilities.directory")).contains("Name=Werkzeug"));
    }

    // The oldest of the kept states restored: the state saved before the
    // restore prunes it - after it is read. Pruned first, it was gone when
    // it was read, and the menu file was written empty.
    void theOldestKeptStateIsRestoredWhole()
    {
        MenuStore store;
        QVERIFY(store.saveFirstState());
        QVERIFY(store.edit(include(QStringLiteral("a.desktop"), QStringLiteral("Games/"))));
        const QByteArray menuWithApp = readFile(store.menuFile());
        for (int i = 0; i < MenuStore::kKeptStates; ++i) {
            // Each its own: two alike would be one.
            writeFile(store.menuFile(), menuWithApp + "<!-- " + QByteArray::number(i) + " -->");
            QVERIFY(store.saveState());
        }
        QVERIFY(store.edit(include(QStringLiteral("b.desktop"), QStringLiteral("Games/"))));
        const auto states = store.savedStates();
        QCOMPARE(states.size(), MenuStore::kKeptStates + 1);
        const QString oldest = states.at(states.size() - 2).id;
        QVERIFY(store.restoreState(oldest));
        const QByteArray menu = readFile(store.menuFile());
        QVERIFY2(menu.contains("a.desktop") && !menu.contains("b.desktop"), menu.constData());
    }

    // Restores back and forth, a change made and undone: no two states
    // alike, the newer kept; a state equal to the menu now is said to be,
    // and restoring it does nothing. Copies saved before go with the next
    // state.
    void noTwoStatesAlike()
    {
        MenuStore store;
        QVERIFY(store.saveFirstState());
        writeFile(store.menuFile(), "<Menu><!-- a --></Menu>");
        QVERIFY(store.saveState());
        const QString a = store.savedStates().constFirst().id;
        writeFile(store.menuFile(), "<Menu><!-- b --></Menu>");
        QVERIFY(store.saveState());
        writeFile(store.menuFile(), "<Menu><!-- c --></Menu>");
        QCOMPARE(store.savedStates().size(), 3);
        QVERIFY(store.currentStates().isEmpty());

        // To a, back to c, to a again - each time the state saved before:
        // c, a, c saved, and one of each kept.
        QVERIFY(store.restoreState(a));
        QVERIFY(store.restoreState(store.savedStates().constFirst().id));
        QVERIFY(store.restoreState(store.savedStates().constFirst().id));
        QCOMPARE(readFile(store.menuFile()), QByteArray("<Menu><!-- a --></Menu>"));
        auto states = store.savedStates();
        QStringList menus;
        for (const auto &state : std::as_const(states)) {
            menus << QString::fromUtf8(readFile(store.statesFolder() + QLatin1Char('/') + state.id + QStringLiteral("/applications-kmenuedit.menu")));
        }
        QCOMPARE(menus,
                 (QStringList{QStringLiteral("<Menu><!-- c --></Menu>"),
                              QStringLiteral("<Menu><!-- a --></Menu>"),
                              QStringLiteral("<Menu><!-- b --></Menu>"),
                              QString()}));
        QCOMPARE(store.currentStates(), QStringList{states.at(1).id});
        // The menu now: nothing restored, nothing saved.
        QVERIFY(store.restoreState(states.at(1).id));
        QCOMPARE(store.savedStates().size(), states.size());

        // Copies an AppGrid saved before this: gone with the next state.
        const QString copy = QStringLiteral("20000101-000000-000");
        QVERIFY(QDir().mkpath(store.statesFolder() + QLatin1Char('/') + copy + QStringLiteral("/desktop-directories")));
        writeFile(store.statesFolder() + QLatin1Char('/') + copy + QStringLiteral("/applications-kmenuedit.menu"), "<Menu><!-- b --></Menu>");
        QCOMPARE(store.savedStates().size(), states.size() + 1);
        writeFile(store.menuFile(), "<Menu><!-- d --></Menu>");
        QVERIFY(store.saveState());
        states = store.savedStates();
        QCOMPARE(states.size(), 5);
        QVERIFY(std::none_of(states.cbegin(), states.cend(), [&](const MenuStore::SavedState &state) {
            return state.id == copy;
        }));

        // A state that lost its menu copy is not the menu now, an empty file.
        writeFile(store.menuFile(), "");
        const QString broken = QStringLiteral("20000101-000000-001");
        QVERIFY(QDir().mkpath(store.statesFolder() + QLatin1Char('/') + broken + QStringLiteral("/desktop-directories")));
        QVERIFY(!store.currentStates().contains(broken));
    }

    // A state folder that holds neither the menu file's copy nor the mark
    // that there was none is no state: nothing restored from it.
    void anIncompleteStateIsNotRestored()
    {
        MenuStore store;
        QVERIFY(store.saveFirstState());
        QVERIFY(store.edit(include(QStringLiteral("a.desktop"), QStringLiteral("Games/"))));
        QVERIFY(store.saveState());
        const QString id = store.savedStates().constFirst().id;
        QVERIFY(QFile::remove(store.statesFolder() + QLatin1Char('/') + id + QStringLiteral("/applications-kmenuedit.menu")));
        QVERIFY(!store.restoreState(id));
        QVERIFY(readFile(store.menuFile()).contains("a.desktop"));
    }

    void anUnknownStateIsNotRestored()
    {
        MenuStore store;
        QVERIFY(store.edit(include(QStringLiteral("a.desktop"), QStringLiteral("Games/"))));
        const QByteArray now = readFile(store.menuFile());
        QVERIFY(!store.restoreState(QStringLiteral("19990101-000000-000")));
        QVERIFY(!store.restoreState(QStringLiteral("../menus")));
        QVERIFY(!store.restoreState(QString()));
        // A folder that is no state: AppGrid's own data folder, above them.
        QVERIFY(!store.restoreState(QStringLiteral("..")));
        QVERIFY(!store.restoreState(QStringLiteral(".")));
        QCOMPARE(readFile(store.menuFile()), now);
    }

    // The system's menu file (as KDE finds it, XDG_MENU_PREFIX) then the
    // user's: its mark later, its move carrying the mark along.
    void theMenusThatTakeNoApps()
    {
        MenuStore store;
        QCOMPARE(store.unallocatedMenus(), QSet<QString>{QStringLiteral("Lost/")});
        writeFile(store.menuFile(), "<Menu><Move><Old>Lost</Old><New>Utilities/Lost</New></Move></Menu>");
        QCOMPARE(store.unallocatedMenus(), QSet<QString>{QStringLiteral("Utilities/Lost/")});
        writeFile(store.menuFile(), "<Menu><Menu><Name>Lost</Name><NotOnlyUnallocated/></Menu></Menu>");
        QVERIFY(store.unallocatedMenus().isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestMenuStore)

#include "test_menustore.moc"
