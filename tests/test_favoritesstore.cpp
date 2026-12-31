/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    FavoritesStore: the favourites' one source of truth in a process (#243).
    The rules pinned here, the owner's decisions of 2026-12-18:
      - membership is KActivities': the store asks its backend to link and
        unlink, and believes only what KActivities lists (setMembers);
      - nothing is persisted without KActivities' confirmation: an add and
        its placement are a preview, written when the member is listed,
        gone without a trace if it never is;
      - unfavourited here, a favourite loses its place at once; unfavourited
        elsewhere (Kickoff), it keeps it for when it comes back;
      - one key per favourite, whatever spelling comes in;
      - a folder stays until the user dissolves it.
    No KActivities, no KService: a fake backend, an injected menu.
*/

#include "favorites/favoritesstore.h"
#include "state/favoritesfolderlogic.h"

#include <QSignalSpy>

#include <QTest>
#include <memory>

using FavoritesFolderLogic::appToken;
using Layout = FavoritesFolderLogic::Layout;
using FavoritesFolderLogic::folderToken;

namespace
{
class FakeBackend : public FavoritesBackend
{
public:
    QStringList calls;
    void link(const FavoriteKey &key) override
    {
        calls.append(QStringLiteral("link ") + key.stored());
    }
    void unlink(const FavoriteKey &key) override
    {
        calls.append(QStringLiteral("unlink ") + key.stored());
    }
    void pinToActivities(const FavoriteKey &key, const QStringList &activityIds) override
    {
        calls.append(QStringLiteral("pin ") + key.stored() + QLatin1Char(' ') + activityIds.join(QLatin1Char(',')));
    }
};

QString s(const char *text)
{
    return QString::fromLatin1(text);
}
FavoritesFolderLogic::Folder folder(const char *id, const QStringList &members)
{
    return {s(id), s("F"), members};
}
QStringList membersOf(const FavoritesStore::Layout &layout, const char *id)
{
    for (const auto &f : layout.folders) {
        if (f.id == QLatin1String(id)) {
            return f.members;
        }
    }
    return {s("<no folder>")};
}
}

class TestFavoritesStore : public QObject
{
    Q_OBJECT

    FakeBackend backend;

    // A store with folder f1 {a}, then b at the top level; a and b favourites.
    std::unique_ptr<FavoritesStore> make()
    {
        backend.calls.clear();
        auto store = std::make_unique<FavoritesStore>(&backend);
        store->setPendingExpiry(200);
        store->setStoredArrangement({{folder("f1", {s("a")})}, {folderToken(s("f1")), appToken(s("b"))}});
        store->setMembers({s("a"), s("b")});
        return store;
    }

private Q_SLOTS:
    // Before KActivities answers, nothing is known: the stored arrangement
    // shows whole.
    void beforeKActivitiesEverythingStoredShows()
    {
        FavoritesStore store(&backend);
        store.setStoredArrangement({{folder("f1", {s("a")})}, {folderToken(s("f1")), appToken(s("b"))}});
        QVERIFY(!store.membersKnown());
        QVERIFY(store.isShown(store.keyOf(s("a"))));
        QVERIFY(store.isShown(store.keyOf(s("b"))));
        store.setMembers({});
        QVERIFY(store.membersKnown());
        QVERIFY(!store.isShown(store.keyOf(s("a"))));
    }

    // An add is a preview until KActivities lists it: shown, linked once,
    // not stored.
    void anAddIsAPreviewUntilConfirmed()
    {
        auto store = make();
        QSignalSpy edited(store.get(), &FavoritesStore::arrangementEdited);
        const FavoriteKey n = store->keyOf(s("n"));
        store->add({n}, {});
        QCOMPARE(backend.calls, QStringList{s("link applications:n")});
        QVERIFY(store->isShown(n));
        QVERIFY(!store->isFavorite(n));
        QCOMPARE(store->shown().tokens.last(), appToken(s("n")));
        QVERIFY(!store->arrangement().tokens.contains(appToken(s("n"))));
        QCOMPARE(edited.count(), 0);
        // Confirmed: stored where it was shown, in one edit.
        store->setMembers({s("a"), s("b"), s("n")});
        QVERIFY(store->isFavorite(n));
        QCOMPARE(store->arrangement().tokens.last(), appToken(s("n")));
        QCOMPARE(edited.count(), 1);
    }

    void anAddIntoAFolderIsStoredThereWhenConfirmed()
    {
        auto store = make();
        const FavoriteKey n = store->keyOf(s("file:///home/u/n.txt"));
        store->add({n}, {s("f1")});
        QCOMPARE(membersOf(store->shown(), "f1"), (QStringList{s("a"), s("/home/u/n.txt")}));
        QCOMPARE(membersOf(store->arrangement(), "f1"), QStringList{s("a")});
        store->setMembers({s("a"), s("b"), s("/home/u/n.txt")});
        QCOMPARE(membersOf(store->arrangement(), "f1"), (QStringList{s("a"), s("/home/u/n.txt")}));
    }

    // Into a folder at a place among its members (a drag into an open
    // folder): there, and stored there.
    void anAddAtAPlaceInAFolder()
    {
        FavoritesStore store(&backend);
        store.setPendingExpiry(200);
        store.setStoredArrangement({{folder("f1", {s("a"), s("c")})}, {folderToken(s("f1"))}});
        store.setMembers({s("a"), s("c")});
        const FavoriteKey n = store.keyOf(s("n"));
        store.add({n}, {s("f1"), 1});
        QCOMPARE(membersOf(store.shown(), "f1"), (QStringList{s("a"), s("n"), s("c")}));
        store.setMembers({s("a"), s("c"), s("n")});
        QCOMPARE(membersOf(store.arrangement(), "f1"), (QStringList{s("a"), s("n"), s("c")}));
    }

    void anAddAtAPlaceIsStoredThere()
    {
        auto store = make();
        const FavoriteKey n = store->keyOf(s("n"));
        store->add({n}, {QString(), 1});
        QCOMPARE(store->shown().tokens, (QStringList{folderToken(s("f1")), appToken(s("n")), appToken(s("b"))}));
        store->setMembers({s("a"), s("b"), s("n")});
        QCOMPARE(store->arrangement().tokens, (QStringList{folderToken(s("f1")), appToken(s("n")), appToken(s("b"))}));
    }

    // Never confirmed: gone, nothing stored, nothing left to see.
    void anUnconfirmedAddLeavesNoTrace()
    {
        auto store = make();
        QSignalSpy edited(store.get(), &FavoritesStore::arrangementEdited);
        const FavoriteKey n = store->keyOf(s("n"));
        store->add({n}, {s("f1")});
        QTRY_VERIFY(!store->isShown(n));
        QCOMPARE(membersOf(store->shown(), "f1"), QStringList{s("a")});
        QCOMPARE(membersOf(store->arrangement(), "f1"), QStringList{s("a")});
        QCOMPARE(edited.count(), 0);
    }

    // Confirmed after the preview expired: a favourite like any other, at
    // the top level's end, its lost placement not applied.
    void aLateConfirmationLandsAtTheEnd()
    {
        auto store = make();
        const FavoriteKey n = store->keyOf(s("n"));
        store->add({n}, {s("f1")});
        QTRY_VERIFY(!store->isShown(n));
        store->setMembers({s("a"), s("b"), s("n")});
        QVERIFY(store->isShown(n));
        QCOMPARE(membersOf(store->shown(), "f1"), QStringList{s("a")});
        QCOMPARE(store->shown().tokens.last(), appToken(s("n")));
    }

    // Already a favourite: nothing to link, the move is stored at once.
    void addingAFavouriteMovesItAtOnce()
    {
        auto store = make();
        QSignalSpy edited(store.get(), &FavoritesStore::arrangementEdited);
        store->add({store->keyOf(s("applications:b"))}, {s("f1")});
        QCOMPARE(backend.calls, QStringList());
        QCOMPARE(membersOf(store->arrangement(), "f1"), (QStringList{s("a"), s("b")}));
        QCOMPARE(edited.count(), 1);
    }

    // A favourite added again with no place, or into the folder it is in,
    // stays where it is: nothing stored.
    void reAddingAFavouriteWhereItIsMovesNothing()
    {
        FavoritesStore store(&backend);
        backend.calls.clear();
        store.setStoredArrangement({{folder("f1", {s("a"), s("c")})}, {folderToken(s("f1")), appToken(s("b"))}});
        store.setMembers({s("a"), s("b"), s("c")});
        QSignalSpy edited(&store, &FavoritesStore::arrangementEdited);
        store.add({store.keyOf(s("b"))}, {});
        store.add({store.keyOf(s("a"))}, {s("f1")});
        QCOMPARE(membersOf(store.arrangement(), "f1"), (QStringList{s("a"), s("c")}));
        QCOMPARE(store.arrangement().tokens, (QStringList{folderToken(s("f1")), appToken(s("b"))}));
        QCOMPARE(edited.count(), 0);
        QCOMPARE(backend.calls, QStringList());
    }

    // The same app added twice before it is listed: linked once, the last
    // placement wins.
    void addedTwiceWhilePendingIsLinkedOnce()
    {
        auto store = make();
        const FavoriteKey n = store->keyOf(s("n"));
        store->add({n}, {});
        store->add({store->keyOf(s("applications:n"))}, {s("f1")});
        QCOMPARE(backend.calls, QStringList{s("link applications:n")});
        store->setMembers({s("a"), s("b"), s("n")});
        QCOMPARE(membersOf(store->arrangement(), "f1"), (QStringList{s("a"), s("n")}));
        QVERIFY(!store->arrangement().tokens.contains(appToken(s("n"))));
    }

    // The folder an add was meant for was dissolved (here or by the other
    // launcher) before KActivities listed it: it lands at the top level.
    void aPendingAddWhoseFolderWentLandsAtTheTop()
    {
        auto store = make();
        const FavoriteKey n = store->keyOf(s("n"));
        store->add({n}, {s("f1")});
        store->setStoredArrangement({{}, {appToken(s("a")), appToken(s("b"))}});
        QVERIFY2(store->shown().tokens.contains(appToken(s("n"))), "the preview shows at the top level");
        store->setMembers({s("a"), s("b"), s("n")});
        QVERIFY(store->arrangement().tokens.contains(appToken(s("n"))));
    }

    // Unfavourited here: unlinked, its place forgotten at once, hidden
    // before KActivities drops it.
    void removingForgetsThePlaceAtOnce()
    {
        auto store = make();
        QSignalSpy edited(store.get(), &FavoritesStore::arrangementEdited);
        const FavoriteKey a = store->keyOf(s("a"));
        store->remove(a);
        QCOMPARE(backend.calls, QStringList{s("unlink applications:a")});
        QVERIFY(!store->isShown(a));
        QCOMPARE(membersOf(store->arrangement(), "f1"), QStringList());
        QCOMPARE(edited.count(), 1);
        store->setMembers({s("b")});
        QVERIFY(!store->isShown(a));
        // Favourited again elsewhere (Kickoff): it shows at once, unplaced.
        store->setMembers({s("a"), s("b")});
        QVERIFY(store->isShown(a));
        QCOMPARE(store->shown().tokens.last(), appToken(s("a")));
    }

    // The unlink never landed: after the wait it is back, without a place.
    void aRemovalThatNeverLandsComesBackUnplaced()
    {
        auto store = make();
        const FavoriteKey a = store->keyOf(s("a"));
        store->remove(a);
        QTRY_VERIFY(store->isShown(a));
        QCOMPARE(membersOf(store->shown(), "f1"), QStringList());
        QCOMPARE(store->shown().tokens.last(), appToken(s("a")));
    }

    // Unfavourited in Kickoff: hidden, its place kept; back, it is there.
    void unfavouritedElsewhereKeepsItsPlace()
    {
        auto store = make();
        QSignalSpy edited(store.get(), &FavoritesStore::arrangementEdited);
        store->setMembers({s("b")});
        QVERIFY(!store->isShown(store->keyOf(s("a"))));
        QCOMPARE(membersOf(store->arrangement(), "f1"), QStringList{s("a")});
        store->setMembers({s("a"), s("b")});
        QVERIFY(store->isShown(store->keyOf(s("a"))));
        QCOMPARE(edited.count(), 0);
    }

    void aHiddenAppKeepsItsPlace()
    {
        auto store = make();
        store->setHidden({s("a")});
        QVERIFY(!store->isShown(store->keyOf(s("a"))));
        QVERIFY(store->isFavorite(store->keyOf(s("a"))));
        QCOMPARE(membersOf(store->arrangement(), "f1"), QStringList{s("a")});
        store->setHidden({});
        QVERIFY(store->isShown(store->keyOf(s("a"))));
    }

    // A link whose URL has a query is hidden by the whole URL: the "?" is
    // an app action's mark only in an app's id (review 2026-12-22, E1).
    void aHiddenLinkWithAQueryIsHidden()
    {
        FavoritesStore store(&backend);
        const QString link = s("https://example.org/page?x=1");
        store.setMembers({link, s("b")});
        QVERIFY(store.isShown(store.keyOf(link)));
        store.setHidden({store.keyOf(link).toString()});
        QVERIFY(!store.isShown(store.keyOf(link)));
        QVERIFY(store.isShown(store.keyOf(s("b"))));
    }

    // An app by the path of its .desktop file, hidden as the recents and the
    // menus spell it, with the scheme: hidden here too.
    void aHiddenAppByPathIsHidden()
    {
        FavoritesStore store(&backend);
        const QString app = s("applications:/opt/tool/tool.desktop");
        store.setMembers({app, s("b")});
        QVERIFY(store.isShown(store.keyOf(app)));
        store.setHidden({QStringLiteral("applications:/opt/tool/tool.desktop")});
        QVERIFY(!store.isShown(store.keyOf(app)));
        QVERIFY(store.isShown(store.keyOf(s("b"))));
    }

    // Any spelling in, one key: a document KActivities lists as its path, a
    // folder stored by its URL, an app with the scheme.
    void anySpellingIsOneFavourite()
    {
        FavoritesStore store(&backend);
        store.setStoredArrangement({{folder("f1", {s("file:///home/u/a.txt")})}, {folderToken(s("f1")), appToken(s("applications:b"))}});
        store.setMembers({s("/home/u/a.txt"), s("b")});
        QCOMPARE(membersOf(store.shown(), "f1"), QStringList{s("/home/u/a.txt")});
        QCOMPARE(store.shown().tokens, (QStringList{folderToken(s("f1")), appToken(s("b"))}));
        QCOMPARE(store.folderOf(store.keyOf(s("file:///home/u/a.txt"))), s("f1"));
    }

    // A new folder of a favourite and an app not yet one: the folder and the
    // favourite are stored at once, the new app joins it when confirmed.
    void aFolderWithANewAppWaitsForIt()
    {
        auto store = make();
        const FavoriteKey b = store->keyOf(s("b"));
        const FavoriteKey n = store->keyOf(s("n"));
        const QString id = store->createFolder({b, n}, s("New"));
        QCOMPARE(membersOf(store->shown(), id.toLatin1().constData()), (QStringList{s("b"), s("n")}));
        QCOMPARE(membersOf(store->arrangement(), id.toLatin1().constData()), QStringList{s("b")});
        store->setMembers({s("a"), s("b"), s("n")});
        QCOMPARE(membersOf(store->arrangement(), id.toLatin1().constData()), (QStringList{s("b"), s("n")}));
    }

    // A folder stays until the user dissolves it (owner, 2026-12-18).
    void aFolderStaysUntilDissolved()
    {
        auto store = make();
        const QString empty = store->createEmptyFolder(s("Empty"));
        QCOMPARE(membersOf(store->arrangement(), empty.toLatin1().constData()), QStringList());
        store->removeFromFolder(s("f1"), store->keyOf(s("a")));
        QCOMPARE(membersOf(store->arrangement(), "f1"), QStringList());
        QVERIFY(store->arrangement().tokens.contains(folderToken(s("f1"))));
        store->ungroup(s("f1"));
        QVERIFY(!store->arrangement().tokens.contains(folderToken(s("f1"))));
    }

    // A reorder from a view: the same favourites in another order, stored.
    // One that would add or drop a favourite is refused.
    void arrangeTakesOnlyAReorder()
    {
        auto store = make();
        QSignalSpy edited(store.get(), &FavoritesStore::arrangementEdited);
        QVERIFY(store->arrange({{folder("f1", {s("a")})}, {appToken(s("b")), folderToken(s("f1"))}}));
        QCOMPARE(store->arrangement().tokens, (QStringList{appToken(s("b")), folderToken(s("f1"))}));
        QVERIFY(!store->arrange({{folder("f1", {s("a")})}, {folderToken(s("f1"))}}));
        QVERIFY(!store->arrange({{folder("f1", {s("a")})}, {folderToken(s("f1")), appToken(s("b")), appToken(s("x"))}}));
        QCOMPARE(edited.count(), 1);
    }

    // A reorder while an add waits: the view sorts what shows, the waiting
    // one included; the reorder is stored, the waiting one keeps waiting.
    void arrangeWhileAnAddWaits()
    {
        auto store = make();
        const FavoriteKey n = store->keyOf(s("n"));
        store->add({n}, {});
        QVERIFY(store->arrange({{folder("f1", {s("a")})}, {appToken(s("n")), appToken(s("b")), folderToken(s("f1"))}}));
        QCOMPARE(store->arrangement().tokens, (QStringList{appToken(s("b")), folderToken(s("f1"))}));
        QVERIFY(store->isShown(n));
        QVERIFY(!store->arrangement().tokens.contains(appToken(s("n"))));
    }

    // The same news again is no news: KActivities repeats itself.
    void theSameInputTwiceIsOneChange()
    {
        auto store = make();
        QSignalSpy changed(store.get(), &FavoritesStore::changed);
        store->setMembers({s("a"), s("b")});
        store->setMembers({s("applications:a"), s("b")});
        store->setStoredArrangement({{folder("f1", {s("a")})}, {folderToken(s("f1")), appToken(s("b"))}});
        store->setHidden({});
        QCOMPARE(changed.count(), 0);
    }

    // Another launcher's save while an add waits: the preview stays on top
    // of the new arrangement.
    void anotherLaunchersSaveKeepsThePreview()
    {
        auto store = make();
        const FavoriteKey n = store->keyOf(s("n"));
        store->add({n}, {s("f1")});
        store->setStoredArrangement({{folder("f1", {s("a"), s("b")})}, {folderToken(s("f1"))}});
        QCOMPARE(membersOf(store->shown(), "f1"), (QStringList{s("a"), s("b"), s("n")}));
    }

    // Every change of what shows is announced; an incoming one is never an
    // edit to store.
    // The order mirrored into KActivities (#243): the arrangement flat - a
    // folder's members where the folder is - favourites only.
    void theOrderIsTheArrangementFlat()
    {
        auto store = make();
        store->setStoredArrangement({{folder("f1", {s("a"), s("x")})}, {appToken(s("b")), folderToken(s("f1"))}});
        const auto order = [&store] {
            QStringList out;
            for (const FavoriteKey &key : store->order()) {
                out.append(key.toString());
            }
            return out;
        };
        QCOMPARE(order(), (QStringList{s("b"), s("a")}));
        store->add({store->keyOf(s("n"))}, {});
        QCOMPARE(order(), (QStringList{s("b"), s("a")})); // waiting: not yet
        store->remove(store->keyOf(s("a")));
        QCOMPARE(order(), QStringList{s("b")});
    }

    // Another launcher process saved since this one last read (#243): an
    // edit here is made on what is stored now, and keeps the other's.
    void anEditIsMadeOnWhatIsStoredNow()
    {
        auto store = make();
        const Layout desk{{{s("f1"), s("Desk"), {s("a"), s("c")}, false}}, {folderToken(s("f1")), appToken(s("b"))}};
        store->setFreshen([&store, desk] {
            store->setStoredArrangement(desk);
        });
        store->setMembers({s("a"), s("b"), s("c")});
        store->removeFromFolder(s("f1"), store->keyOf(s("a")));
        QCOMPARE(store->arrangement().folders.at(0).name, s("Desk"));
        QCOMPARE(membersOf(store->arrangement(), "f1"), QStringList{s("c")});
    }

    // A reorder from a view of the older copy: its order, on what is stored
    // now - the other launcher's rename and its new app stay.
    void aReorderKeepsAnotherLaunchersEdit()
    {
        auto store = make();
        store->setMembers({s("a"), s("b"), s("c")});
        const Layout seen = store->shown(); // f1 {a}, b, c (c unplaced)
        Layout candidate = seen;
        candidate.tokens = {appToken(s("b")), folderToken(s("f1")), appToken(s("c"))};
        const Layout other{{{s("f1"), s("Desk"), {s("a")}, false}}, {folderToken(s("f1")), appToken(s("b")), appToken(s("c")), appToken(s("d"))}};
        store->setFreshen([&store, other] {
            store->setMembers({s("a"), s("b"), s("c"), s("d")});
            store->setStoredArrangement(other);
        });
        QVERIFY(store->arrange(candidate));
        QCOMPARE(store->arrangement().tokens, (QStringList{appToken(s("b")), folderToken(s("f1")), appToken(s("c")), appToken(s("d"))}));
        QCOMPARE(store->arrangement().folders.at(0).name, s("Desk"));
    }

    // Two adds waiting, placed at the top level's start: shown n1, n2, then
    // the rest. KActivities lists the second first: it is stored where it
    // shows - not one further, as its index applied to what is stored
    // without the first put it; the first, listed later, goes in before it.
    void addsConfirmedOutOfOrderStayWhereTheyShow()
    {
        auto store = make(); // f1 {a}, b
        const FavoriteKey n1 = store->keyOf(s("n1"));
        const FavoriteKey n2 = store->keyOf(s("n2"));
        store->add({n1, n2}, {QString(), 0});
        const QStringList seen{appToken(s("n1")), appToken(s("n2")), folderToken(s("f1")), appToken(s("b"))};
        QCOMPARE(store->shown().tokens, seen);
        store->setMembers({s("a"), s("b"), s("n2")});
        QCOMPARE(store->shown().tokens, seen);
        QCOMPARE(store->arrangement().tokens, (QStringList{appToken(s("n2")), folderToken(s("f1")), appToken(s("b"))}));
        store->setMembers({s("a"), s("b"), s("n2"), s("n1")});
        QCOMPARE(store->shown().tokens, seen);
        QCOMPARE(store->arrangement().tokens, seen);
    }

    // The same in a folder.
    void addsIntoAFolderConfirmedOutOfOrder()
    {
        auto store = make(); // f1 {a}, b
        const FavoriteKey n1 = store->keyOf(s("n1"));
        const FavoriteKey n2 = store->keyOf(s("n2"));
        store->add({n1, n2}, {s("f1"), 0});
        QCOMPARE(membersOf(store->shown(), "f1"), (QStringList{s("n1"), s("n2"), s("a")}));
        store->setMembers({s("a"), s("b"), s("n2")});
        QCOMPARE(membersOf(store->shown(), "f1"), (QStringList{s("n1"), s("n2"), s("a")}));
        store->setMembers({s("a"), s("b"), s("n2"), s("n1")});
        QCOMPARE(membersOf(store->arrangement(), "f1"), (QStringList{s("n1"), s("n2"), s("a")}));
    }

    // Pinning to activities goes to KActivities through the backend - for
    // a favourite, and for one that is none here: pinned to another
    // activity only, or an app to be favourited on one (review
    // 2026-12-18: the menu did nothing for those). An empty key, nothing.
    void pinningIsTheBackends()
    {
        auto store = make();
        store->pinToActivities(store->keyOf(s("a")), {s("act1")});
        store->pinToActivities(store->keyOf(s("x")), {});
        store->pinToActivities(store->keyOf(QString()), {s("act1")});
        QCOMPARE(backend.calls, (QStringList{s("pin applications:a act1"), s("pin applications:x ")}));
        QVERIFY(!store->isShown(store->keyOf(s("x")))); // until KActivities lists it
        // Removed here, then pinned before KActivities carried it out: kept.
        const FavoriteKey b = store->keyOf(s("b"));
        store->remove(b);
        QVERIFY(!store->isShown(b));
        store->pinToActivities(b, {});
        QVERIFY(store->isShown(b));
    }

    // Its folder gone, an add placed at a member index goes to the top
    // level's end - not to that index read as a top-level one (review
    // 2026-12-18).
    void anAddWhoseFolderWentGoesToTheEnd()
    {
        auto store = make();
        store->add({store->keyOf(s("n"))}, {s("f1"), 0});
        store->setStoredArrangement({{}, {appToken(s("a")), appToken(s("b"))}});
        QCOMPARE(store->shown().tokens, (QStringList{appToken(s("a")), appToken(s("b")), appToken(s("n"))}));
        store->setMembers({s("a"), s("b"), s("n")});
        QCOMPARE(store->arrangement().tokens, (QStringList{appToken(s("a")), appToken(s("b")), appToken(s("n"))}));
    }

    // Several keys at one place, one already there: it stays, and the
    // others take the place given - no gap where it would have gone.
    void severalAtAPlaceLeaveNoGap()
    {
        auto store = make(); // f1 {a}, b
        store->add({store->keyOf(s("a")), store->keyOf(s("n"))}, {s("f1"), 0});
        QCOMPARE(membersOf(store->shown(), "f1"), (QStringList{s("n"), s("a")}));
    }

    void incomingChangesAreNotEdits()
    {
        auto store = make();
        QSignalSpy changed(store.get(), &FavoritesStore::changed);
        QSignalSpy edited(store.get(), &FavoritesStore::arrangementEdited);
        store->setMembers({s("a"), s("b"), s("c")});
        store->setStoredArrangement({{}, {appToken(s("b"))}});
        store->setHidden({s("b")});
        QCOMPARE(changed.count(), 3);
        QCOMPARE(edited.count(), 0);
    }
};

QTEST_GUILESS_MAIN(TestFavoritesStore)
#include "test_favoritesstore.moc"
