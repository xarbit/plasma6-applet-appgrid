/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    FavoriteKey: one favourite, one key, whatever spelling it comes in (#243).
    Pinned here: every spelling of one favourite gives the same key; a key
    made again from itself is itself (idempotent); the key's stored form is
    exactly what KActivities stores (FavoriteId::normalized), so the folder
    layout and KActivities can never disagree; keys compare and hash by that
    one form. The menu-id lookup is injected: pure, no KService.
*/

#include "favorites/favoriteid.h"
#include "favorites/favoritekey.h"

#include <QHash>
#include <QSet>
#include <QTest>

namespace
{
// A menu that knows two apps by another name: "alias.desktop" is
// "real.desktop", "kde4-old.desktop" is "org.kde.old.desktop".
QString menuIdOf(const QString &storageId)
{
    if (storageId == QLatin1String("alias.desktop") || storageId == QLatin1String("real.desktop")) {
        return QStringLiteral("real.desktop");
    }
    if (storageId == QLatin1String("kde4-old.desktop") || storageId == QLatin1String("org.kde.old.desktop")) {
        return QStringLiteral("org.kde.old.desktop");
    }
    return {};
}
}

class TestFavoriteKey : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void everySpellingGivesTheKey_data()
    {
        QTest::addColumn<QString>("spelling");
        QTest::addColumn<QString>("key");
        // Apps: by their menu id, without the scheme.
        QTest::newRow("app") << QStringLiteral("real.desktop") << QStringLiteral("real.desktop");
        QTest::newRow("app, scheme") << QStringLiteral("applications:real.desktop") << QStringLiteral("real.desktop");
        QTest::newRow("app by another name") << QStringLiteral("alias.desktop") << QStringLiteral("real.desktop");
        QTest::newRow("app by another name, scheme") << QStringLiteral("applications:alias.desktop") << QStringLiteral("real.desktop");
        QTest::newRow("app the menu does not know") << QStringLiteral("unknown.desktop") << QStringLiteral("unknown.desktop");
        QTest::newRow("app with a colon in its id") << QStringLiteral("My:App.desktop") << QStringLiteral("My:App.desktop");
        // A jump-list action: verbatim, as KActivities stores it (#64).
        QTest::newRow("action") << QStringLiteral("alias.desktop?action=new") << QStringLiteral("alias.desktop?action=new");
        QTest::newRow("action, scheme") << QStringLiteral("applications:alias.desktop?action=new") << QStringLiteral("alias.desktop?action=new");
        // A role: as it is.
        QTest::newRow("preferred role") << QStringLiteral("preferred://browser") << QStringLiteral("preferred://browser");
        // A local document: its cleaned path, from a path or a file URL.
        QTest::newRow("path") << QStringLiteral("/home/u/a.txt") << QStringLiteral("/home/u/a.txt");
        QTest::newRow("file URL") << QStringLiteral("file:///home/u/a.txt") << QStringLiteral("/home/u/a.txt");
        QTest::newRow("file URL, encoded") << QStringLiteral("file:///home/u/a%20b.txt") << QStringLiteral("/home/u/a b.txt");
        QTest::newRow("path with a space") << QStringLiteral("/home/u/a b.txt") << QStringLiteral("/home/u/a b.txt");
        QTest::newRow("path with a literal %20") << QStringLiteral("/home/u/a%20b.txt") << QStringLiteral("/home/u/a%20b.txt");
        QTest::newRow("path, dot segments") << QStringLiteral("/home/u/x/../a.txt") << QStringLiteral("/home/u/a.txt");
        QTest::newRow("file URL, dot segments") << QStringLiteral("file:///home/u/./x/../a.txt") << QStringLiteral("/home/u/a.txt");
        QTest::newRow("folder, trailing slash") << QStringLiteral("/home/u/dir/") << QStringLiteral("/home/u/dir");
        QTest::newRow("folder URL, trailing slash") << QStringLiteral("file:///home/u/dir/") << QStringLiteral("/home/u/dir");
        QTest::newRow("path, double slash") << QStringLiteral("/home//u/a.txt") << QStringLiteral("/home/u/a.txt");
        QTest::newRow("path named like an app") << QStringLiteral("/home/u/alias.desktop") << QStringLiteral("/home/u/alias.desktop");
        // Any other URL: as it is.
        QTest::newRow("web") << QStringLiteral("https://kde.org/") << QStringLiteral("https://kde.org/");
        QTest::newRow("remote file") << QStringLiteral("smb://nas/share/a.txt") << QStringLiteral("smb://nas/share/a.txt");
        QTest::newRow("file URL, localhost") << QStringLiteral("file://localhost/home/u/a.txt") << QStringLiteral("/home/u/a.txt");
        QTest::newRow("scheme alone") << QStringLiteral("applications:") << QString();
        QTest::newRow("empty") << QString() << QString();
    }
    void everySpellingGivesTheKey()
    {
        QFETCH(QString, spelling);
        QFETCH(QString, key);
        const FavoriteKeys keys(&menuIdOf);
        QCOMPARE(keys.of(spelling).toString(), key);
    }

    // Made again from itself, a key is itself: a stored key, read back, is
    // the same favourite, never a third spelling.
    void aKeyIsItsOwnKey_data()
    {
        everySpellingGivesTheKey_data();
    }
    void aKeyIsItsOwnKey()
    {
        QFETCH(QString, spelling);
        const FavoriteKeys keys(&menuIdOf);
        const FavoriteKey once = keys.of(spelling);
        QCOMPARE(keys.of(once.toString()), once);
        QCOMPARE(keys.of(once.stored()), once);
    }

    // The stored form is KActivities' own (AppGridFavoritesModel::storeId):
    // the layout and the favourites list are keyed alike.
    void theStoredFormIsKActivities_data()
    {
        everySpellingGivesTheKey_data();
    }
    void theStoredFormIsKActivities()
    {
        QFETCH(QString, spelling);
        const FavoriteKeys keys(&menuIdOf);
        QCOMPARE(keys.of(spelling).stored(), FavoriteId::normalized(spelling, &menuIdOf));
    }

    void keysOfOneFavouriteAreEqualAndHashAlike()
    {
        const FavoriteKeys keys(&menuIdOf);
        const FavoriteKey a = keys.of(QStringLiteral("file:///home/u/a.txt"));
        const FavoriteKey b = keys.of(QStringLiteral("/home/u/a.txt"));
        QCOMPARE(a, b);
        QCOMPARE(qHash(a), qHash(b));
        QSet<FavoriteKey> set{a, b, keys.of(QStringLiteral("alias.desktop")), keys.of(QStringLiteral("applications:real.desktop"))};
        QCOMPARE(set.size(), 2);
        QVERIFY(keys.of(QStringLiteral("real.desktop")) != keys.of(QStringLiteral("real.desktop?action=new")));
    }

    void whatAKeyIs()
    {
        const FavoriteKeys keys(&menuIdOf);
        QVERIFY(FavoriteKey().isEmpty());
        QVERIFY(keys.of(QString()).isEmpty());
        QVERIFY(keys.of(QStringLiteral("file:///home/u/a.txt")).isDocument());
        QVERIFY(keys.of(QStringLiteral("https://kde.org/")).isDocument());
        QVERIFY(!keys.of(QStringLiteral("alias.desktop")).isDocument());
        QVERIFY(!keys.of(QStringLiteral("preferred://browser")).isDocument());
    }

    // An app by the path of its .desktop file - Kickoff's spelling for one
    // from outside the menu ("applications:/home/u/Desktop/x.desktop") -
    // is an app, and stays one: without its scheme the key read as the
    // document at that path, and removing it unlinked the document (#243:
    // a favourite from Kickoff came back each time it was removed).
    void anAppByItsPathIsNoDocument()
    {
        const FavoriteKeys keys;
        const QString kickoff = QStringLiteral("applications:/home/u/Desktop/x.desktop");
        const FavoriteKey app = keys.of(kickoff);
        QVERIFY(!app.isDocument());
        QCOMPARE(app.stored(), kickoff);
        QCOMPARE(keys.of(app.toString()), app);
        QCOMPARE(keys.of(app.stored()), app);
        QVERIFY(app != keys.of(QStringLiteral("/home/u/Desktop/x.desktop")));
    }

    // Without a menu, documents are still one key; apps are taken as they
    // come (the scheme still goes).
    void withoutAMenu()
    {
        const FavoriteKeys keys;
        QCOMPARE(keys.of(QStringLiteral("file:///home/u/a.txt")).toString(), QStringLiteral("/home/u/a.txt"));
        QCOMPARE(keys.of(QStringLiteral("applications:alias.desktop")).toString(), QStringLiteral("alias.desktop"));
        QCOMPARE(keys.of(QStringLiteral("alias.desktop")).toString(), QStringLiteral("alias.desktop"));
    }
};

QTEST_GUILESS_MAIN(TestFavoriteKey)
#include "test_favoritekey.moc"
