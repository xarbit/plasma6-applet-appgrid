/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    MenuStore: the user's menu file read fresh and written whole - a new
    or empty one started, a broken one never written over - and the
    groups' .directory files copied, renamed, given an icon or made, with
    the menu file written after them. In QStandardPaths' test mode: never
    the user's own menu. What KSycoca then reads is test_menuspec's.
*/

#include "menuedits.h"
#include "menustore.h"

#include <QDir>
#include <QFile>
#include <QSaveFile>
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
};

QTEST_GUILESS_MAIN(TestMenuStore)

#include "test_menustore.moc"
