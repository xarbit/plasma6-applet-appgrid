/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    SearchTerms: the words an app is found by beyond its translated fields -
    the untranslated ones, and those of the apps of its kind.
*/

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

#include "apps/appmodel.h"
#include "apps/searchterms.h"

class TestSearchTerms : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void untranslatedWordsTheTranslationLacks();
    void onlyNarrowKindsShareWords();
    void anAppIsFoundByItsKind();
    void anAppTakesTheWordsOfItsKind();
    void aBroadKindSharesNothing();
    void anUntranslatedNameIsNeverLent();
};

namespace
{
AppEntry app(const QString &name, const QStringList &categories, const QStringList &keywords, const QString &genericName = {})
{
    AppEntry entry;
    entry.name = name;
    entry.storageId = name.toLower() + QStringLiteral(".desktop");
    entry.desktopCategories = categories;
    entry.keywords = keywords;
    entry.genericName = genericName;
    return entry;
}
}

// Under a German desktop KService gives the German keywords: "console" is
// only in the untranslated ones, and only that is added.
void TestSearchTerms::untranslatedWordsTheTranslationLacks()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("org.kde.konsole.desktop"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(
        "[Desktop Entry]\nType=Application\nName=Konsole\nName[de]=Konsole\n"
        "GenericName=Terminal\nGenericName[de]=Terminal\n"
        "Keywords=terminal;console;shell;\nKeywords[de]=Terminal;Konsole;Befehl;\n");
    file.close();
    const QStringList translated{QStringLiteral("Konsole"),
                                 QStringLiteral("Terminal"),
                                 QStringLiteral("Terminal"),
                                 QStringLiteral("Konsole"),
                                 QStringLiteral("Befehl")};
    QCOMPARE(SearchTerms::untranslatedOf(path, translated), (QStringList{QStringLiteral("console"), QStringLiteral("shell")}));
    QVERIFY(SearchTerms::untranslatedOf(QString(), translated).isEmpty());
}

void TestSearchTerms::onlyNarrowKindsShareWords()
{
    QVERIFY(SearchTerms::isSpecificCategory(QStringLiteral("TerminalEmulator")));
    QVERIFY(SearchTerms::isSpecificCategory(QStringLiteral("WebBrowser")));
    QVERIFY(!SearchTerms::isSpecificCategory(QStringLiteral("System")));
    QVERIFY(!SearchTerms::isSpecificCategory(QStringLiteral("Qt")));
    QVERIFY(!SearchTerms::isSpecificCategory(QStringLiteral("X-KDE-Utilities-Desktop")));
    QVERIFY(!SearchTerms::isSpecificCategory(QString()));
    QVERIFY(!SearchTerms::isSpecificCategory(QStringLiteral("Core")));
    QVERIFY(!SearchTerms::isSpecificCategory(QStringLiteral("TrayIcon")));
}

// Thunderbird's English texts say "mail", never "email"; its category does.
void TestSearchTerms::anAppIsFoundByItsKind()
{
    QCOMPARE(SearchTerms::kindWords({QStringLiteral("Network"), QStringLiteral("Email")}), QStringList{QStringLiteral("Email")});
    QCOMPARE(SearchTerms::kindWords({QStringLiteral("System"), QStringLiteral("TerminalEmulator"), QStringLiteral("X-KDE-Utilities")}),
             QStringList{QStringLiteral("Terminal Emulator")});
    QCOMPARE(SearchTerms::kindWords({QStringLiteral("IDE"), QStringLiteral("WebBrowser")}),
             (QStringList{QStringLiteral("IDE"), QStringLiteral("Web Browser")}));
    QVERIFY(SearchTerms::kindWords({QStringLiteral("Qt"), QStringLiteral("KDE"), QStringLiteral("Office")}).isEmpty());
}

// Ghostty's .desktop file does not say "console"; Konsole's does: as two
// terminals, Ghostty is found by it too - but never by Konsole's name.
void TestSearchTerms::anAppTakesTheWordsOfItsKind()
{
    QVector<AppEntry> apps{
        app(QStringLiteral("Konsole"),
            {QStringLiteral("System"), QStringLiteral("TerminalEmulator")},
            {QStringLiteral("terminal"), QStringLiteral("console"), QStringLiteral("konsole")},
            QStringLiteral("Terminal")),
        app(QStringLiteral("Ghostty"), {QStringLiteral("System"), QStringLiteral("TerminalEmulator")}, {QStringLiteral("terminal"), QStringLiteral("tty")}),
        app(QStringLiteral("Firefox"), {QStringLiteral("Network"), QStringLiteral("WebBrowser")}, {QStringLiteral("internet")}),
    };
    apps[0].searchTerms = {QStringLiteral("shell")};
    SearchTerms::addRelated(apps);
    const QStringList ghostty = apps.at(1).relatedTerms;
    QVERIFY2(ghostty.contains(QStringLiteral("console")), qPrintable(ghostty.join(u',')));
    QVERIFY2(ghostty.contains(QStringLiteral("shell")), qPrintable(ghostty.join(u',')));
    QVERIFY2(!ghostty.contains(QStringLiteral("konsole"), Qt::CaseInsensitive), qPrintable(ghostty.join(u',')));
    QVERIFY2(!ghostty.contains(QStringLiteral("terminal"), Qt::CaseInsensitive), "its own word is not added again");
    QVERIFY(apps.at(0).relatedTerms.contains(QStringLiteral("tty")));
    QVERIFY2(apps.at(2).relatedTerms.isEmpty(), "the only browser, and System/Network are too broad to share");
}

void TestSearchTerms::aBroadKindSharesNothing()
{
    QVector<AppEntry> apps;
    for (int i = 0; i < 13; ++i) {
        apps.append(app(QStringLiteral("Game%1").arg(i), {QStringLiteral("ArcadeGame")}, {QStringLiteral("word%1").arg(i)}));
    }
    SearchTerms::addRelated(apps);
    for (const AppEntry &entry : std::as_const(apps)) {
        QVERIFY(entry.relatedTerms.isEmpty());
    }
}

// German desktop: Nautilus is "Dateien", its English name "Files" rides in
// its searchTerms - still a name, never lent to Dolphin.
void TestSearchTerms::anUntranslatedNameIsNeverLent()
{
    QVector<AppEntry> apps{
        app(QStringLiteral("Dateien"), {QStringLiteral("FileManager")}, {QStringLiteral("directory")}),
        app(QStringLiteral("Dolphin"), {QStringLiteral("FileManager")}, {QStringLiteral("dateimanager")}),
    };
    apps[0].searchTerms = {QStringLiteral("Files"), QStringLiteral("folder")};
    apps[0].untranslatedName = QStringLiteral("Files");
    SearchTerms::addRelated(apps);
    const QStringList dolphin = apps.at(1).relatedTerms;
    QVERIFY2(!dolphin.contains(QStringLiteral("Files"), Qt::CaseInsensitive), qPrintable(dolphin.join(u',')));
    QVERIFY(dolphin.contains(QStringLiteral("folder")));
}

QTEST_GUILESS_MAIN(TestSearchTerms)
#include "test_searchterms.moc"
