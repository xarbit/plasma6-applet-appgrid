/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Coverage for FavoriteId::normalized — the rule that decides under which id a
    favourite is stored (#64). The crux: a jump-list action id is kept verbatim
    (so the action persists, unlike Kicker which drops it), while a plain app id
    is canonicalised to "applications:<menuId>". The menu-id lookup is injected,
    so this is pure — no KService, no KActivities.
*/

#include "apps/favoriteid.h"

#include <QTest>
#include <QUrl>

class TestFavoriteId : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    // A URL dropped from another program (#243), taken as Kickoff takes it:
    // an installed app - by its
    // menu id - only when its .desktop file lies in an applications
    // directory (the XDG rule KDE trusts too); one elsewhere is an app by
    // its path, as Kickoff links it, shown and run only as KDE trusts it.
    // The former QML rule took any path with "/applications/" in it for an
    // installed app.
    void aDroppedUrlIsAnAppOnlyInAnApplicationsDirectory_data()
    {
        QTest::addColumn<QString>("url");
        QTest::addColumn<QString>("id");
        const auto doc = [](const char *u) {
            return QString::fromLatin1(u);
        };
        QTest::newRow("menu app") << doc("file:///usr/share/applications/org.kde.kate.desktop") << doc("applications:org.kde.kate.desktop");
        QTest::newRow("subdirectory") << doc("file:///usr/share/applications/kde/foo.desktop") << doc("applications:kde-foo.desktop");
        QTest::newRow("user dir") << doc("file:///home/u/.local/share/applications/my%20app.desktop") << doc("applications:my app.desktop");
        QTest::newRow("flatpak") << doc("file:///var/lib/flatpak/exports/share/applications/org.x.App.desktop") << doc("applications:org.x.App.desktop");
        QTest::newRow("outside") << doc("file:///home/u/Desktop/foo.desktop") << doc("applications:/home/u/Desktop/foo.desktop");
        QTest::newRow("a folder named applications") << doc("file:///home/u/Downloads/applications/evil.desktop")
                                                     << doc("applications:/home/u/Downloads/applications/evil.desktop");
        QTest::newRow("a directory that only starts like one")
            << doc("file:///usr/share/applications-evil/x.desktop") << doc("applications:/usr/share/applications-evil/x.desktop");
        QTest::newRow("out with ..") << doc("file:///usr/share/applications/../../../home/u/x.desktop") << doc("applications:/home/u/x.desktop");
        QTest::newRow("not a .desktop file") << doc("file:///usr/share/applications/readme.txt") << doc("file:///usr/share/applications/readme.txt");
        QTest::newRow("a document") << doc("file:///home/u/notes.txt") << doc("file:///home/u/notes.txt");
        QTest::newRow("a web link") << doc("https://example.org/page?x=1") << doc("https://example.org/page?x=1");
        QTest::newRow("a web link to a .desktop file") << doc("https://example.org/x.desktop") << doc("https://example.org/x.desktop");
        QTest::newRow("plain http") << doc("http://example.org/") << doc("http://example.org/");
        QTest::newRow("a share") << doc("smb://host/share/x.odt") << doc("smb://host/share/x.odt");
        QTest::newRow("ftp") << doc("ftp://example.org/x") << doc("ftp://example.org/x");
        QTest::newRow("javascript") << doc("javascript:alert(1)") << QString();
        QTest::newRow("a scheme nobody knows") << doc("nonsense-scheme://x") << QString();
    }
    void aDroppedUrlIsAnAppOnlyInAnApplicationsDirectory()
    {
        QFETCH(QString, url);
        QFETCH(QString, id);
        const QByteArray home = qgetenv("XDG_DATA_HOME");
        const QByteArray dirs = qgetenv("XDG_DATA_DIRS");
        qputenv("XDG_DATA_HOME", "/home/u/.local/share");
        qputenv("XDG_DATA_DIRS", "/usr/share:/var/lib/flatpak/exports/share");
        const QString got = FavoriteId::ofDroppedUrl(QUrl(url));
        qputenv("XDG_DATA_HOME", home);
        qputenv("XDG_DATA_DIRS", dirs);
        QCOMPARE(got, id);
    }

    void documentUrlOfAPathOrAUrl();

    // An app the menu does not know (uninstalled, or no resolver): its bare
    // and its prefixed spelling are one stored form, and each finds the
    // other among the stored variants. They were two: "x.desktop" stayed
    // bare, "applications:x.desktop" kept the scheme, and removing the one
    // left the other (#243).
    void anUnknownAppIsOneStoredForm()
    {
        const auto none = [](const QString &) {
            return QString();
        };
        const QString bare = FavoriteId::normalized(QStringLiteral("gone.desktop"), none);
        QCOMPARE(bare, QStringLiteral("applications:gone.desktop"));
        QCOMPARE(FavoriteId::normalized(QStringLiteral("applications:gone.desktop"), none), bare);
        const QStringList stored{QStringLiteral("gone.desktop"), QStringLiteral("applications:gone.desktop"), QStringLiteral("other.desktop")};
        QCOMPARE(FavoriteId::variantsOf(stored, QStringLiteral("gone.desktop"), none),
                 (QStringList{QStringLiteral("gone.desktop"), QStringLiteral("applications:gone.desktop")}));
        QCOMPARE(FavoriteId::normalized(QStringLiteral("preferred://browser"), none), QStringLiteral("preferred://browser"));
        QCOMPARE(FavoriteId::normalized(QStringLiteral("applications:"), none), QString());
    }

    // file://localhost/x is the local file /x (RFC 8089), to open and to key.
    void aLocalhostFileUrlIsTheLocalFile()
    {
        const QUrl url = FavoriteId::documentUrl(QStringLiteral("file://localhost/home/u/a.txt"));
        QVERIFY(url.isLocalFile());
        QCOMPARE(url.toLocalFile(), QStringLiteral("/home/u/a.txt"));
        QCOMPARE(FavoriteId::documentUrl(QStringLiteral("file://LocalHost/home/u/a.txt")).toLocalFile(), QStringLiteral("/home/u/a.txt"));
        QCOMPARE(FavoriteId::documentUrl(QStringLiteral("smb://localhost/share/a.txt")).host(), QStringLiteral("localhost"));
    }
    // A resolver that must never be consulted for action ids — asserts the
    // action branch returns before touching it.
    void actionIdKeptVerbatim()
    {
        const auto resolver = [](const QString &) -> QString {
            return QStringLiteral("should.not.be.used.desktop");
        };
        const QString id = QStringLiteral("applications:org.kde.spectacle.desktop?action=RecordScreen");
        QCOMPARE(FavoriteId::normalized(id, resolver), id);
    }

    // A bare action id keeps its action and gets the scheme, so it is the
    // same favourite as the prefixed one: the recents row (bare ids) did
    // not find a favourite action (stored prefixed), and one action could
    // be stored in both spellings (review 2026-12-14 second round, C4-DS).
    void bareActionIdGetsTheScheme()
    {
        const auto resolver = [](const QString &) {
            return QStringLiteral("should.not.be.used.desktop");
        };
        const QString id = QStringLiteral("org.kde.spectacle.desktop?action=RecordScreen");
        QCOMPARE(FavoriteId::normalized(id, resolver), QStringLiteral("applications:") + id);
        QCOMPARE(FavoriteId::variantsOf({QStringLiteral("applications:") + id}, id, resolver), QStringList{QStringLiteral("applications:") + id});
        QCOMPARE(FavoriteId::variantsOf({id}, QStringLiteral("applications:") + id, resolver), QStringList{id});
    }

    // A plain app is canonicalised to applications:<menuId>, whatever id form
    // came in (a .desktop path here).
    void plainAppCanonicalised()
    {
        QString seen;
        const auto resolver = [&seen](const QString &storageId) -> QString {
            seen = storageId;
            return QStringLiteral("org.kde.dolphin.desktop");
        };
        const QString result = FavoriteId::normalized(QStringLiteral("dolphin.desktop"), resolver);
        QCOMPARE(seen, QStringLiteral("dolphin.desktop"));
        QCOMPARE(result, QStringLiteral("applications:org.kde.dolphin.desktop"));
        // A path, even to a .desktop file, is a document - as the model has
        // always stored it; only this function resolved it until it became
        // the one rule (review 2026-12-14, R1-DS (C)).
        seen.clear();
        QCOMPARE(FavoriteId::normalized(QStringLiteral("/usr/share/applications/org.kde.dolphin.desktop"), resolver),
                 QStringLiteral("/usr/share/applications/org.kde.dolphin.desktop"));
        QVERIFY(seen.isEmpty());
    }

    void alreadyPrefixedPlainAppIsStable()
    {
        const auto resolver = [](const QString &) {
            return QStringLiteral("org.kde.dolphin.desktop");
        };
        const QString id = QStringLiteral("applications:org.kde.dolphin.desktop");
        QCOMPARE(FavoriteId::normalized(id, resolver), id);
    }

    // An unresolvable plain id (resolver returns empty) is left as-is rather
    // than being rewritten to "applications:".
    void unresolvedPlainIdUntouched()
    {
        const auto resolver = [](const QString &) {
            return QString();
        };
        const QString id = QStringLiteral("preferred://browser");
        QCOMPARE(FavoriteId::normalized(id, resolver), id);
    }

    void emptyId()
    {
        const auto resolver = [](const QString &) {
            return QStringLiteral("x.desktop");
        };
        QVERIFY(FavoriteId::normalized(QString(), resolver).isEmpty());
    }

    void classifiesDocuments_data()
    {
        QTest::addColumn<QString>("id");
        QTest::addColumn<bool>("isDocument");

        QTest::newRow("plain app") << QStringLiteral("org.kde.dolphin.desktop") << false;
        QTest::newRow("prefixed app") << QStringLiteral("applications:org.kde.dolphin.desktop") << false;
        QTest::newRow("app action") << QStringLiteral("applications:org.kde.spectacle.desktop?action=RecordScreen") << false;
        QTest::newRow("preferred") << QStringLiteral("preferred://browser") << false;
        QTest::newRow("file url") << QStringLiteral("file:///home/u/pic.png") << true;
        QTest::newRow("local path") << QStringLiteral("/home/u/pic.png") << true;
        QTest::newRow("remote url") << QStringLiteral("smb://host/share/x.txt") << true;
        QTest::newRow("empty") << QString() << false;
        QTest::newRow("colon in the name") << QStringLiteral("My:App.desktop") << false;
        QTest::newRow("colon, action") << QStringLiteral("My:App.desktop?action=new") << false;
        QTest::newRow("desktop file as a document") << QStringLiteral("file:///home/u/x.desktop") << true;
        QTest::newRow("mailto") << QStringLiteral("mailto:someone@example.org") << true;
    }

    void classifiesDocuments()
    {
        QFETCH(QString, id);
        QFETCH(bool, isDocument);
        QCOMPARE(FavoriteId::isDocument(id), isDocument);
    }

    // A document is keyed as KActivities stores it - a local file as its
    // cleaned path - without touching the file (review 2026-12-14, C1-DS and
    // R1-DS (C)).
    void aDocumentIsItsCleanedPath()
    {
        const auto resolver = [](const QString &) -> QString {
            return QStringLiteral("must-not-be-asked");
        };
        QCOMPARE(FavoriteId::normalized(QStringLiteral("/home/u/docs/../notes.pdf"), resolver), QStringLiteral("/home/u/notes.pdf"));
        QCOMPARE(FavoriteId::normalized(QStringLiteral("file:///home/u/./notes.pdf"), resolver), QStringLiteral("/home/u/notes.pdf"));
        QCOMPARE(FavoriteId::normalized(QStringLiteral("/no/such/dir/a.pdf"), resolver), QStringLiteral("/no/such/dir/a.pdf"));
        QCOMPARE(FavoriteId::normalized(QStringLiteral("https://kde.org/page"), resolver), QStringLiteral("https://kde.org/page"));
    }

    // An app favourited by an older version can be stored bare and prefixed at
    // once; both are the same favourite, so removing it must find both.
    void variantsOfFindsLegacyAndPrefixedEntries()
    {
        const auto resolver = [](const QString &storageId) -> QString {
            return storageId.endsWith(QLatin1String(".desktop")) ? storageId : QString();
        };
        const QStringList stored{
            QStringLiteral("claude-desktop.desktop"),
            QStringLiteral("applications:claude-desktop.desktop"),
            QStringLiteral("applications:org.kde.kate.desktop"),
            QStringLiteral("applications:claude-desktop.desktop?action=new-window"),
            QStringLiteral("/home/user/notes.pdf"),
        };
        const QStringList both{QStringLiteral("claude-desktop.desktop"), QStringLiteral("applications:claude-desktop.desktop")};
        // Found from either spelling of the id.
        QCOMPARE(FavoriteId::variantsOf(stored, QStringLiteral("claude-desktop.desktop"), resolver), both);
        QCOMPARE(FavoriteId::variantsOf(stored, QStringLiteral("applications:claude-desktop.desktop"), resolver), both);
        // A jump-list action is its own favourite.
        QCOMPARE(FavoriteId::variantsOf(stored, QStringLiteral("applications:claude-desktop.desktop?action=new-window"), resolver),
                 QStringList{QStringLiteral("applications:claude-desktop.desktop?action=new-window")});
        // Unrelated and unknown ids.
        QCOMPARE(FavoriteId::variantsOf(stored, QStringLiteral("org.kde.kate.desktop"), resolver),
                 QStringList{QStringLiteral("applications:org.kde.kate.desktop")});
        QVERIFY(FavoriteId::variantsOf(stored, QStringLiteral("gone.desktop"), resolver).isEmpty());
        QVERIFY(FavoriteId::variantsOf(stored, QString(), resolver).isEmpty());
    }

    // The app models key favourites on bare storage ids: the scheme goes,
    // bare ids and documents stay as they are, empty rows drop out.
    void plainIdsStripTheScheme()
    {
        QVERIFY(FavoriteId::plainIds({}).isEmpty());
        const QStringList stored{
            QStringLiteral("applications:firefox.desktop"),
            QString(),
            QStringLiteral("kate.desktop"),
            QStringLiteral("applications:vivaldi.desktop?action=new-window"),
            QStringLiteral("/home/user/notes.pdf"),
        };
        const QStringList expected{
            QStringLiteral("firefox.desktop"),
            QStringLiteral("kate.desktop"),
            QStringLiteral("vivaldi.desktop?action=new-window"),
            QStringLiteral("/home/user/notes.pdf"),
        };
        QCOMPARE(FavoriteId::plainIds(stored), expected);
    }

    // What a favourite that is no installed app points at: a document or an
    // address whole, "?" and all; only an app by its path loses its jump
    // action. The "?" cut a file and a web address short (review
    // 2026-12-27, A3-DS, C6-DS).
    void aNoAppFavouriteKeepsItsQuestionMark()
    {
        QCOMPARE(FavoriteId::noAppTarget(QStringLiteral("https://h/p?q=1")), QStringLiteral("https://h/p?q=1"));
        QCOMPARE(FavoriteId::noAppTarget(QStringLiteral("/x/What?.txt")), QStringLiteral("/x/What?.txt"));
        QCOMPARE(FavoriteId::noAppTarget(QStringLiteral("https://h/p?action=x")), QStringLiteral("https://h/p?action=x"));
        QCOMPARE(FavoriteId::noAppTarget(QStringLiteral("/opt/x.desktop?action=new")), QStringLiteral("/opt/x.desktop"));
        QCOMPARE(FavoriteId::noAppTarget(QStringLiteral("/opt/x.desktop")), QStringLiteral("/opt/x.desktop"));
    }
};

// The document a favourite names, as a URL: a stored path is a file, any
// other id the URL it is. Written three times before, one each for the
// store, the link and the launch (review 2026-12-15, C4-SO).
void TestFavoriteId::documentUrlOfAPathOrAUrl()
{
    QCOMPARE(FavoriteId::documentUrl(QStringLiteral("/home/u/notes.txt")), QUrl::fromLocalFile(QStringLiteral("/home/u/notes.txt")));
    QCOMPARE(FavoriteId::documentUrl(QStringLiteral("file:///home/u/notes.txt")), QUrl(QStringLiteral("file:///home/u/notes.txt")));
    QCOMPARE(FavoriteId::documentUrl(QStringLiteral("https://kde.org/x")), QUrl(QStringLiteral("https://kde.org/x")));
}

QTEST_MAIN(TestFavoriteId)
#include "test_favoriteid.moc"
