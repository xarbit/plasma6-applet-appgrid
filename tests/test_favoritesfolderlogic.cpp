/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Unit tests for FavoritesFolderLogic - the pure layout transforms behind
    the favourites folders (issue #18): the structural rules (normalize), what
    a user edit applies to (materialize), every edit, and the storage
    round-trip. None of them looks at which apps are favourites except
    materialize, which only appends.
*/

#include <QSet>
#include <QTest>

#include "favorites/favoritesfolderlogic.h"

using namespace FavoritesFolderLogic;

namespace
{
QString app(const char *sid)
{
    return appToken(QString::fromLatin1(sid));
}
QString fold(const char *id)
{
    return folderToken(QString::fromLatin1(id));
}
QString sid(const char *s)
{
    return QString::fromLatin1(s);
}
Folder folder(const char *id, const QStringList &members, const QString &name = QStringLiteral("F"))
{
    return Folder{QString::fromLatin1(id), name, members};
}
}

class TestFavoritesFolderLogic : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void normalizeKeepsOnePlacePerApp();
    void normalizeGivesEveryFolderOneToken();
    void normalizeIsIdempotent();
    void normalizeKeepsAppsThatAreNotFavourites();
    void materializeAppendsUnplacedFavouritesOnly();
    void createFolderTakesTheFirstMembersPlace();
    void createFolderPullsMembersOutOfOtherFolders();
    void createEmptyFolderGoesLast();
    void addToFolderMovesAnApp();
    void removeFromFolderPlacesTheAppAfterTheFolder();
    void removeAppForgetsItEverywhere();
    void dissolveFolderFreesMembersInPlace();
    void moveTokenAndMoveMember();
    void insertAppPlacesOnce();
    void renameAndGlobalKeepTheRest();
    void unknownFolderEditsChangeNothing();
    void newFolderIdsDiffer();
    void legacyJsonReadsBack();
};

void TestFavoritesFolderLogic::normalizeKeepsOnePlacePerApp()
{
    // a is in two folders and at the top level: the first folder keeps it.
    Layout in;
    in.folders = {folder("f1", {sid("a"), sid("b")}), folder("f2", {sid("a"), sid("c")})};
    in.tokens = {app("a"), fold("f1"), fold("f2"), app("d"), app("d")};
    const Layout out = normalize(in);
    QCOMPARE(out.folders.at(0).members, (QStringList{sid("a"), sid("b")}));
    QCOMPARE(out.folders.at(1).members, QStringList{sid("c")});
    QCOMPARE(out.tokens, (QStringList{fold("f1"), fold("f2"), app("d")}));
}

void TestFavoritesFolderLogic::normalizeGivesEveryFolderOneToken()
{
    // f2 has no token (appended), f9 is unknown (dropped), f1 repeats once.
    Layout in;
    in.folders = {folder("f1", {}), folder("f2", {})};
    in.tokens = {fold("f9"), fold("f1"), app("x"), fold("f1"), QStringLiteral("junk")};
    const Layout out = normalize(in);
    QCOMPARE(out.tokens, (QStringList{fold("f1"), app("x"), fold("f2")}));
}

void TestFavoritesFolderLogic::normalizeIsIdempotent()
{
    Layout in;
    in.folders = {folder("f1", {sid("a"), sid("a")}), folder("f1", {sid("z")})};
    in.tokens = {app("a"), fold("f1")};
    const Layout once = normalize(in);
    QCOMPARE(normalize(once), once);
    QCOMPARE(once.folders.size(), 1); // a repeated folder id goes
}

void TestFavoritesFolderLogic::normalizeKeepsAppsThatAreNotFavourites()
{
    // The layout is the user's arrangement: an app KActivities does not list
    // (yet) keeps its place - nothing here even knows the favourites.
    Layout in;
    in.folders = {folder("f1", {sid("c")}), folder("f2", {sid("d")})};
    in.tokens = {fold("f1"), app("b"), fold("f2"), app("a")};
    QCOMPARE(normalize(in), in);
}

void TestFavoritesFolderLogic::materializeAppendsUnplacedFavouritesOnly()
{
    Layout in;
    in.folders = {folder("f1", {sid("c")})};
    in.tokens = {app("b"), fold("f1")};
    const Layout out = materialize(in, {sid("a"), sid("b"), sid("c"), sid("e")});
    // b and c are placed; a and e append in favourites order. Nothing is
    // removed for not being a favourite.
    QCOMPARE(out.tokens, (QStringList{app("b"), fold("f1"), app("a"), app("e")}));
    QCOMPARE(materialize(in, {}), in);
}

void TestFavoritesFolderLogic::createFolderTakesTheFirstMembersPlace()
{
    Layout in;
    in.tokens = {app("a"), app("b"), app("c"), app("d")};
    const Layout out = createFolder(in, sid("f1"), {sid("c"), sid("a")}, QStringLiteral("New"));
    QCOMPARE(out.tokens, (QStringList{app("b"), fold("f1"), app("d")}));
    QCOMPARE(out.folders.first().members, (QStringList{sid("c"), sid("a")}));
    QCOMPARE(out.folders.first().name, QStringLiteral("New"));
}

void TestFavoritesFolderLogic::createFolderPullsMembersOutOfOtherFolders()
{
    Layout in;
    in.folders = {folder("f1", {sid("a"), sid("b")})};
    in.tokens = {fold("f1"), app("c")};
    const Layout out = createFolder(in, sid("f2"), {sid("c"), sid("b")}, QStringLiteral("G"));
    QCOMPARE(out.folders.at(0).members, QStringList{sid("a")});
    QCOMPARE(out.folders.at(1).members, (QStringList{sid("c"), sid("b")}));
    QCOMPARE(out.tokens, (QStringList{fold("f1"), fold("f2")}));
}

void TestFavoritesFolderLogic::createEmptyFolderGoesLast()
{
    Layout in;
    in.tokens = {app("a")};
    const Layout out = createFolder(in, sid("f1"), {}, QStringLiteral("Empty"));
    QCOMPARE(out.tokens, (QStringList{app("a"), fold("f1")}));
    QVERIFY(out.folders.first().members.isEmpty());
    // An id already taken changes nothing.
    QCOMPARE(createFolder(out, sid("f1"), {sid("a")}, QStringLiteral("X")), out);
}

void TestFavoritesFolderLogic::addToFolderMovesAnApp()
{
    Layout in;
    in.folders = {folder("f1", {sid("a")}), folder("f2", {sid("b")})};
    in.tokens = {fold("f1"), fold("f2"), app("c")};
    Layout out = addToFolder(in, sid("f1"), sid("c"));
    QCOMPARE(out.folders.at(0).members, (QStringList{sid("a"), sid("c")}));
    QCOMPARE(out.tokens, (QStringList{fold("f1"), fold("f2")}));
    out = addToFolder(out, sid("f2"), sid("a"));
    QCOMPARE(out.folders.at(0).members, QStringList{sid("c")});
    QCOMPARE(out.folders.at(1).members, (QStringList{sid("b"), sid("a")}));
}

void TestFavoritesFolderLogic::removeFromFolderPlacesTheAppAfterTheFolder()
{
    Layout in;
    in.folders = {folder("f1", {sid("a"), sid("b")})};
    in.tokens = {app("x"), fold("f1"), app("y")};
    const Layout out = removeFromFolder(in, sid("f1"), sid("a"));
    QCOMPARE(out.folders.first().members, QStringList{sid("b")});
    QCOMPARE(out.tokens, (QStringList{app("x"), fold("f1"), app("a"), app("y")}));
    // Not a member there: nothing changes.
    QCOMPARE(removeFromFolder(out, sid("f1"), sid("x")), out);
}

void TestFavoritesFolderLogic::removeAppForgetsItEverywhere()
{
    Layout in;
    in.folders = {folder("f1", {sid("a"), sid("b")})};
    in.tokens = {fold("f1"), app("c")};
    QCOMPARE(removeApp(in, sid("b")).folders.first().members, QStringList{sid("a")});
    QCOMPARE(removeApp(in, sid("c")).tokens, QStringList{fold("f1")});
}

void TestFavoritesFolderLogic::dissolveFolderFreesMembersInPlace()
{
    Layout in;
    in.folders = {folder("f1", {sid("a"), sid("b")})};
    in.tokens = {app("x"), fold("f1"), app("y")};
    const Layout out = dissolveFolder(in, sid("f1"));
    QVERIFY(out.folders.isEmpty());
    QCOMPARE(out.tokens, (QStringList{app("x"), app("a"), app("b"), app("y")}));
}

void TestFavoritesFolderLogic::moveTokenAndMoveMember()
{
    Layout in;
    in.folders = {folder("f1", {sid("a"), sid("b"), sid("c")})};
    in.tokens = {app("x"), fold("f1"), app("y")};
    QCOMPARE(moveToken(in, 2, 0).tokens, (QStringList{app("y"), app("x"), fold("f1")}));
    QCOMPARE(moveToken(in, 0, 9), in); // out of range
    QCOMPARE(moveMember(in, sid("f1"), 0, 2).folders.first().members, (QStringList{sid("b"), sid("c"), sid("a")}));
    QCOMPARE(moveMember(in, sid("f1"), 0, 3), in);
}

void TestFavoritesFolderLogic::insertAppPlacesOnce()
{
    Layout in;
    in.folders = {folder("f1", {sid("a")})};
    in.tokens = {app("x"), fold("f1")};
    // a leaves its folder for the top level at index 1.
    const Layout out = insertApp(in, sid("a"), 1);
    QCOMPARE(out.tokens, (QStringList{app("x"), app("a"), fold("f1")}));
    QVERIFY(out.folders.first().members.isEmpty());
    QCOMPARE(insertApp(in, sid("n"), 99).tokens.last(), app("n"));
}

void TestFavoritesFolderLogic::renameAndGlobalKeepTheRest()
{
    Layout in;
    in.folders = {folder("f1", {sid("a")}, QStringLiteral("Old"))};
    in.tokens = {fold("f1")};
    const Layout renamed = renameFolder(in, sid("f1"), QStringLiteral("New"));
    QCOMPARE(renamed.folders.first().name, QStringLiteral("New"));
    QCOMPARE(renamed.folders.first().members, QStringList{sid("a")});
    QVERIFY(setFolderGlobal(in, sid("f1"), true).folders.first().global);
}

void TestFavoritesFolderLogic::unknownFolderEditsChangeNothing()
{
    Layout in;
    in.tokens = {app("a")};
    QCOMPARE(addToFolder(in, sid("nope"), sid("a")), in);
    QCOMPARE(removeFromFolder(in, sid("nope"), sid("a")), in);
    QCOMPARE(renameFolder(in, sid("nope"), QStringLiteral("x")), in);
    QCOMPARE(dissolveFolder(in, sid("nope")), in);
    QCOMPARE(moveMember(in, sid("nope"), 0, 0), in);
}

void TestFavoritesFolderLogic::newFolderIdsDiffer()
{
    QSet<QString> ids;
    for (int i = 0; i < 100; ++i) {
        ids.insert(newFolderId());
    }
    QCOMPARE(ids.size(), 100);
    QVERIFY(newFolderId().startsWith(QStringLiteral("f-")));
}

void TestFavoritesFolderLogic::legacyJsonReadsBack()
{
    // The pre-release on-disk form the store migrates from.
    const QStringList json{QStringLiteral("{\"id\":\"f1\",\"members\":[\"a\",\"b\"],\"name\":\"Games\"}"),
                           QStringLiteral("{\"global\":true,\"id\":\"f2\",\"members\":[],\"name\":\"Work\"}"),
                           QStringLiteral("not json")};
    QList<Folder> expected{folder("f1", {sid("a"), sid("b")}, QStringLiteral("Games")), folder("f2", {}, QStringLiteral("Work"))};
    expected[1].global = true;
    QCOMPARE(foldersFromVariant(foldersFromJsonList(json)), expected);
    QCOMPARE(foldersFromVariant(foldersToVariant(expected)), expected);
}

QTEST_GUILESS_MAIN(TestFavoritesFolderLogic)
#include "test_favoritesfolderlogic.moc"
