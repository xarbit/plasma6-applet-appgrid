/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Unit tests for FavoritesGroupedModel - the favourites tab with folders
    (issue #18). The rules pinned here: the layout is the user's arrangement
    and only a user edit changes it (one layoutEdited per edit); the rows are
    the layout filtered to the favourites, new favourites after it; a
    favourites list - in batches, from Kickoff - never moves anything; a drag
    edits nothing until it is committed.
*/

#include <QAbstractItemModelTester>
#include <QSignalSpy>
#include <QTest>

#include "favorites/favoritesfolderlogic.h"
#include "favorites/favoritesgroupedmodel.h"

namespace
{
QString sid(const char *s)
{
    return QString::fromLatin1(s);
}
FavoritesFolderLogic::Folder folder(const char *id, const QStringList &members, const char *name = "F")
{
    return {sid(id), sid(name), members};
}
QString app(const char *s)
{
    return FavoritesFolderLogic::appToken(sid(s));
}
QString fold(const char *id)
{
    return FavoritesFolderLogic::folderToken(sid(id));
}

// A model over a store of its own that links nothing: what a view sees of
// a store, fed as KActivities and appgridrc feed it.
class NullBackend : public FavoritesBackend
{
public:
    void link(const FavoriteKey &) override
    {
    }
    void unlink(const FavoriteKey &) override
    {
    }
    void pinToActivities(const FavoriteKey &, const QStringList &) override
    {
    }
};
struct Grouped {
    NullBackend backend;
    FavoritesStore store{&backend};
    FavoritesGroupedModel model{&store};
};

// The visible rows as "a" (an app's storage id) or "[f1]" (a folder).
QStringList rows(const FavoritesGroupedModel &m)
{
    QStringList out;
    for (int i = 0; i < m.rowCount(); ++i) {
        const QModelIndex idx = m.index(i, 0);
        if (idx.data(AbstractGroupedModel::EntryTypeRole).toInt() == AbstractGroupedModel::Folder) {
            out.append(QLatin1Char('[') + idx.data(AbstractGroupedModel::FolderIdRole).toString() + QLatin1Char(']'));
        } else {
            out.append(idx.data(AbstractGroupedModel::StorageIdRole).toString());
        }
    }
    return out;
}
}

class TestFavoritesGroupedModel : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void theFavouritesApiIsTheStores();
    void favouritesShowInLayoutOrderNewOnesAfter();
    void sortedAlphabeticallyKeepsEveryFavourite();
    void sortedAlphabeticallyFoldersFirst();
    void sortedAlphabeticallyAsTheAppGridSorts();
    void unknownFavouritesShowEverything();
    void noFavouritesLeftShowsNone();
    void favouritesInBatchesNeverMoveAnything();
    void anUnfavouritedAppKeepsItsPlace();
    void incomingChangesAreNeverEdits();
    void anEditAppliesToWhatIsShownAndEmitsOnce();
    void moveEntryAnimatesAndEdits();
    void dragEditsNothingUntilCommitted();
    void cancelledOrAbandonedDragLeavesTheLayout();
    void draggingAFolderMovesItsToken();
    void dragInFromAnotherTabShowsAtOnceAndStays();
    void dragInsideAFolderReordersMembers();
    void storedLayoutArrivingMidDragWaits();
    void addToFolderShowsANonFavouriteAtOnce();
    void aFavouriteThatNeverArrivesLeavesTheFolder();
    void folderEditsKeepTheirPlaces();
    void groupingOffFoldsOutAndMembersDoNotMove();
    void groupingOffMakesNoGroup();
    void enterFolderGoBackAndAVanishedFolder();
    void aDocumentInEitherSpellingIsOneFavourite();
    void aStoredLayoutWithTwoSpellingsIsOneEntry();
    void anAppByAnotherNameIsTheSameFavourite();
    void everyEditTakesEitherSpelling();
    void aFavouriteListedInAnOlderSpellingIsOne();
    void aDeletedFileIsHiddenAndKeepsItsPlace();
    void aFolderStaysUntilTheUserDissolvesIt();
    void createFolderAnnouncesAUniqueId();
    void folderRowsListShownMembersOnly();
    void folderOfMemberReadsTheLayout();
    void aMemberThatIsNoFavouriteIsInNoFolder();
    void aNewFolderFromInsideAFolderShowsAtTheTop();
    void aHiddenFavouriteDoesNotShowButKeepsItsPlace();
    void favoriteFoldersPropertyFollowsTheGrid();
    void modelContractHolds();
};

void TestFavoritesGroupedModel::favouritesShowInLayoutOrderNewOnesAfter()
{
    Grouped g;
    FavoritesGroupedModel &m = g.model;
    g.store.setStoredArrangement({{folder("f1", {sid("c")})}, {app("b"), fold("f1")}});
    g.store.setMembers({sid("a"), sid("b"), sid("c")});
    QCOMPARE(rows(m), (QStringList{sid("b"), sid("[f1]"), sid("a")}));
}

void TestFavoritesGroupedModel::unknownFavouritesShowEverything()
{
    // No favourites known yet (KActivities not up): show the arrangement as
    // stored rather than an empty tab.
    Grouped g;
    FavoritesGroupedModel &m = g.model;
    g.store.setStoredArrangement({{}, {app("a"), app("b")}});
    QCOMPARE(rows(m), (QStringList{sid("a"), sid("b")}));
}

void TestFavoritesGroupedModel::noFavouritesLeftShowsNone()
{
    // Known and empty is not unknown: with every favourite removed, neither
    // the apps nor a folder's members still show (review 2026-12-13,
    // C2-GLM).
    Grouped g;
    FavoritesGroupedModel &m = g.model;
    g.store.setStoredArrangement({{folder("f1", {sid("c")})}, {app("a"), fold("f1")}});
    g.store.setMembers({sid("a"), sid("c")});
    QCOMPARE(rows(m), (QStringList{sid("a"), sid("[f1]")}));
    g.store.setMembers({});
    // The folder stays - an empty folder is the user's own - but empty.
    QCOMPARE(rows(m), QStringList{sid("[f1]")});
    QVERIFY(m.folderMembers(sid("f1")).isEmpty());
}

void TestFavoritesGroupedModel::favouritesInBatchesNeverMoveAnything()
{
    // The reported bug: an app placed between two folders came back after the
    // folders after a restart, because the first batch lacked it.
    const QStringList stored{fold("f1"), app("b"), fold("f2"), app("a")};
    Grouped g;
    FavoritesGroupedModel &m = g.model;
    QSignalSpy edits(&m, &FavoritesGroupedModel::layoutEdited);
    g.store.setStoredArrangement({{folder("f1", {sid("c")}), folder("f2", {sid("d")})}, stored});
    g.store.setMembers({sid("a"), sid("c")});
    g.store.setMembers({sid("a"), sid("c"), sid("d")});
    g.store.setMembers({sid("a"), sid("b"), sid("c"), sid("d")});
    QCOMPARE(m.layout().tokens, stored);
    QCOMPARE(rows(m), (QStringList{sid("[f1]"), sid("b"), sid("[f2]"), sid("a")}));
    QCOMPARE(edits.count(), 0);
}

void TestFavoritesGroupedModel::anUnfavouritedAppKeepsItsPlace()
{
    // Unfavourited in Kickoff: gone from the grid and from its folder, its
    // place kept - favourited again, it is back where it was.
    Grouped g;
    FavoritesGroupedModel &m = g.model;
    g.store.setStoredArrangement({{folder("f1", {sid("a"), sid("b")})}, {fold("f1"), app("c"), app("d")}});
    g.store.setMembers({sid("a"), sid("b"), sid("c"), sid("d")});
    g.store.setMembers({sid("a"), sid("d")});
    QCOMPARE(rows(m), (QStringList{sid("[f1]"), sid("d")}));
    QCOMPARE(m.folderMembers(sid("f1")), QStringList{sid("a")});
    g.store.setMembers({sid("a"), sid("b"), sid("c"), sid("d")});
    QCOMPARE(rows(m), (QStringList{sid("[f1]"), sid("c"), sid("d")}));
    QCOMPARE(m.folderMembers(sid("f1")), (QStringList{sid("a"), sid("b")}));
}

void TestFavoritesGroupedModel::incomingChangesAreNeverEdits()
{
    Grouped g;
    FavoritesGroupedModel &m = g.model;
    QSignalSpy edits(&m, &FavoritesGroupedModel::layoutEdited);
    g.store.setStoredArrangement({{folder("f1", {sid("a")})}, {fold("f1")}});
    g.store.setMembers({sid("a"), sid("z")});
    g.store.setStoredArrangement({{folder("f1", {sid("a")}), folder("f2", {})}, {fold("f2"), fold("f1")}});
    QCOMPARE(edits.count(), 0);
    QCOMPARE(rows(m), (QStringList{sid("[f2]"), sid("[f1]"), sid("z")}));
}

void TestFavoritesGroupedModel::anEditAppliesToWhatIsShownAndEmitsOnce()
{
    // z is a favourite the layout does not place: it shows last, and an edit
    // takes it into the layout where it shows.
    Grouped g;
    FavoritesGroupedModel &m = g.model;
    g.store.setStoredArrangement({{folder("f1", {})}, {app("a"), fold("f1")}});
    g.store.setMembers({sid("a"), sid("z")});
    QSignalSpy edits(&m, &FavoritesGroupedModel::layoutEdited);
    m.renameFolder(sid("f1"), QStringLiteral("Games"));
    QCOMPARE(edits.count(), 1);
    QCOMPARE(m.layout().tokens, (QStringList{app("a"), fold("f1"), app("z")}));
    QCOMPARE(m.folderName(sid("f1")), QStringLiteral("Games"));
    m.renameFolder(sid("f1"), QStringLiteral("Games")); // no change, no edit
    QCOMPARE(edits.count(), 1);
}

void TestFavoritesGroupedModel::moveEntryAnimatesAndEdits()
{
    Grouped g;
    FavoritesGroupedModel &m = g.model;
    g.store.setStoredArrangement({{}, {app("a"), app("b"), app("c")}});
    g.store.setMembers({sid("a"), sid("b"), sid("c")});
    QSignalSpy moved(&m, &QAbstractItemModel::rowsMoved);
    QSignalSpy reset(&m, &QAbstractItemModel::modelReset);
    QSignalSpy edits(&m, &FavoritesGroupedModel::layoutEdited);
    QVERIFY(m.moveEntry(0, 2));
    QCOMPARE(rows(m), (QStringList{sid("b"), sid("c"), sid("a")}));
    QCOMPARE(moved.count(), 1);
    QCOMPARE(reset.count(), 0);
    QCOMPARE(edits.count(), 1);
    QCOMPARE(m.layout().tokens, (QStringList{app("b"), app("c"), app("a")}));
    QVERIFY(!m.moveEntry(1, 1));
}

void TestFavoritesGroupedModel::dragEditsNothingUntilCommitted()
{
    Grouped g;
    FavoritesGroupedModel &m = g.model;
    g.store.setStoredArrangement({{folder("f1", {sid("x")}), folder("f2", {sid("y")})}, {fold("f1"), fold("f2"), app("g")}});
    g.store.setMembers({sid("g"), sid("x"), sid("y")});
    QSignalSpy edits(&m, &FavoritesGroupedModel::layoutEdited);
    QVERIFY(m.beginDrag(2));
    QVERIFY(m.isDragging());
    m.dragTo(1); // between the two folders
    m.dragTo(0);
    m.dragTo(1);
    QCOMPARE(rows(m), (QStringList{sid("[f1]"), sid("g"), sid("[f2]")}));
    QCOMPARE(edits.count(), 0);
    QCOMPARE(m.layout().tokens, (QStringList{fold("f1"), fold("f2"), app("g")}));
    m.commitDrag();
    QVERIFY(!m.isDragging());
    QCOMPARE(edits.count(), 1);
    QCOMPARE(m.layout().tokens, (QStringList{fold("f1"), app("g"), fold("f2")}));
}

void TestFavoritesGroupedModel::cancelledOrAbandonedDragLeavesTheLayout()
{
    const QStringList stored{app("a"), app("b"), app("c")};
    Grouped g;
    FavoritesGroupedModel &m = g.model;
    g.store.setStoredArrangement({{}, stored});
    g.store.setMembers({sid("a"), sid("b"), sid("c")});
    QSignalSpy edits(&m, &FavoritesGroupedModel::layoutEdited);
    QVERIFY(m.beginDrag(0));
    m.dragTo(2);
    m.cancelDrag();
    QCOMPARE(rows(m), (QStringList{sid("a"), sid("b"), sid("c")}));
    // A new drag while one is open drops the old one first.
    QVERIFY(m.beginDrag(0));
    m.dragTo(1);
    QVERIFY(m.beginDrag(2));
    QCOMPARE(rows(m), (QStringList{sid("a"), sid("b"), sid("c")}));
    QCOMPARE(edits.count(), 0);
    QCOMPARE(m.layout().tokens, stored);
}

void TestFavoritesGroupedModel::draggingAFolderMovesItsToken()
{
    Grouped g;
    FavoritesGroupedModel &m = g.model;
    g.store.setStoredArrangement({{folder("f1", {sid("x")})}, {app("a"), fold("f1")}});
    g.store.setMembers({sid("a"), sid("x")});
    QVERIFY(m.beginDrag(1));
    QCOMPARE(m.dragRow(), 1);
    m.dragTo(0);
    QCOMPARE(m.dragRow(), 0);
    m.commitDrag();
    QCOMPARE(m.layout().tokens, (QStringList{fold("f1"), app("a")}));
}

void TestFavoritesGroupedModel::dragInFromAnotherTabShowsAtOnceAndStays()
{
    Grouped g;
    FavoritesGroupedModel &m = g.model;
    g.store.setStoredArrangement({{}, {app("a"), app("b")}});
    g.store.setMembers({sid("a"), sid("b")});
    QSignalSpy edits(&m, &FavoritesGroupedModel::layoutEdited);
    QVERIFY(m.beginDragNew(sid("n"), 1));
    QCOMPARE(rows(m), (QStringList{sid("a"), sid("n"), sid("b")}));
    m.dragTo(0);
    QCOMPARE(rows(m), (QStringList{sid("n"), sid("a"), sid("b")}));
    QCOMPARE(edits.count(), 0);
    m.commitDrag();
    // Not a favourite yet (the store links it now): it shows, pending, in
    // place - and nothing is stored before KActivities lists it (owner's
    // decision of 2026-12-18, #243).
    QCOMPARE(edits.count(), 0);
    QCOMPARE(rows(m), (QStringList{sid("n"), sid("a"), sid("b")}));
    QVERIFY(!m.layout().tokens.contains(app("n")));
    g.store.setMembers({sid("a"), sid("b"), sid("n")});
    QCOMPARE(edits.count(), 1);
    QCOMPARE(rows(m), (QStringList{sid("n"), sid("a"), sid("b")}));
    QCOMPARE(m.layout().tokens, (QStringList{app("n"), app("a"), app("b")}));

    // Cancelled, it is gone again.
    QVERIFY(m.beginDragNew(sid("q"), -1));
    QCOMPARE(rows(m).last(), sid("q"));
    m.cancelDrag();
    QVERIFY(!rows(m).contains(sid("q")));
}

void TestFavoritesGroupedModel::dragInsideAFolderReordersMembers()
{
    Grouped g;
    FavoritesGroupedModel &m = g.model;
    g.store.setStoredArrangement({{folder("f1", {sid("a"), sid("b"), sid("c")})}, {fold("f1")}});
    g.store.setMembers({sid("a"), sid("b"), sid("c")});
    m.enterFolder(sid("f1"));
    QCOMPARE(rows(m), (QStringList{sid("a"), sid("b"), sid("c")}));
    QVERIFY(m.beginDrag(0));
    m.dragTo(2);
    m.commitDrag();
    QCOMPARE(rows(m), (QStringList{sid("b"), sid("c"), sid("a")}));
    m.goBack();
    QCOMPARE(m.folderMembers(sid("f1")), (QStringList{sid("b"), sid("c"), sid("a")}));
}

void TestFavoritesGroupedModel::storedLayoutArrivingMidDragWaits()
{
    // Another launcher saves while a drag is open: the drag keeps its copy,
    // and its commit is the user's latest word.
    Grouped g;
    FavoritesGroupedModel &m = g.model;
    g.store.setStoredArrangement({{}, {app("a"), app("b")}});
    g.store.setMembers({sid("a"), sid("b")});
    QVERIFY(m.beginDrag(0));
    g.store.setStoredArrangement({{}, {app("b"), app("a")}});
    QCOMPARE(rows(m), (QStringList{sid("a"), sid("b")}));
    m.dragTo(1);
    m.commitDrag();
    QCOMPARE(m.layout().tokens, (QStringList{app("b"), app("a")}));
}

void TestFavoritesGroupedModel::addToFolderShowsANonFavouriteAtOnce()
{
    Grouped g;
    FavoritesGroupedModel &m = g.model;
    g.store.setStoredArrangement({{folder("f1", {sid("a")})}, {fold("f1")}});
    g.store.setMembers({sid("a")});
    m.addToFolder(sid("f1"), sid("n")); // the UI favourites it in the same step
    QCOMPARE(m.folderMembers(sid("f1")), (QStringList{sid("a"), sid("n")}));
}

// The add to KActivities failed (kactivitymanagerd could not write, QA7):
// the app never becomes a favourite. Shown while it is on its way, it does
// not stay in the folder for good (review 2026-12-14 second round, C8-GLM).
void TestFavoritesGroupedModel::aFavouriteThatNeverArrivesLeavesTheFolder()
{
    Grouped g;
    FavoritesGroupedModel &m = g.model;
    g.store.setStoredArrangement({{folder("f1", {sid("a")})}, {fold("f1")}});
    g.store.setMembers({sid("a")});
    m.addToFolder(sid("f1"), sid("n"));
    m.addToFolder(sid("f1"), sid("m"));
    QCOMPARE(m.folderMembers(sid("f1")), (QStringList{sid("a"), sid("n"), sid("m")}));
    g.store.setMembers({sid("a"), sid("m")}); // m arrived, n did not
    QTRY_COMPARE_WITH_TIMEOUT(m.folderMembers(sid("f1")), (QStringList{sid("a"), sid("m")}), 8000);
}

void TestFavoritesGroupedModel::folderEditsKeepTheirPlaces()
{
    Grouped g;
    FavoritesGroupedModel &m = g.model;
    g.store.setStoredArrangement({{folder("f1", {sid("a"), sid("b")})}, {app("x"), fold("f1"), app("y")}});
    g.store.setMembers({sid("a"), sid("b"), sid("x"), sid("y")});
    m.removeFromFolder(sid("f1"), sid("a"));
    QCOMPARE(rows(m), (QStringList{sid("x"), sid("[f1]"), sid("a"), sid("y")}));
    m.ungroupFolder(sid("f1"));
    QCOMPARE(rows(m), (QStringList{sid("x"), sid("b"), sid("a"), sid("y")}));
    m.forgetApp(sid("x"));
    QVERIFY(!m.layout().tokens.contains(app("x")));
}

void TestFavoritesGroupedModel::groupingOffFoldsOutAndMembersDoNotMove()
{
    Grouped g;
    FavoritesGroupedModel &m = g.model;
    g.store.setStoredArrangement({{folder("f1", {sid("a"), sid("b")})}, {app("x"), fold("f1"), app("y")}});
    g.store.setMembers({sid("a"), sid("b"), sid("x"), sid("y")});
    m.setGroupingEnabled(false);
    QCOMPARE(rows(m), (QStringList{sid("x"), sid("a"), sid("b"), sid("y")}));
    QVERIFY(!m.beginDrag(1)); // a folded-out member
    QVERIFY(!m.moveEntry(1, 0));
    QVERIFY(m.moveEntry(3, 0));
    QCOMPARE(rows(m), (QStringList{sid("y"), sid("x"), sid("a"), sid("b")}));
    m.setGroupingEnabled(true);
    QCOMPARE(rows(m), (QStringList{sid("y"), sid("x"), sid("[f1]")}));
}

// Groups off: none is made, from apps held on each other or empty - made,
// it went into the layout unseen and came up when groups were turned on
// (QA 2026-12-20, Kingproone).
void TestFavoritesGroupedModel::groupingOffMakesNoGroup()
{
    Grouped g;
    FavoritesGroupedModel &m = g.model;
    g.store.setMembers({sid("a"), sid("b"), sid("c")});
    m.setGroupingEnabled(false);
    QVERIFY(m.createFolderFromMembers({sid("a"), sid("b")}, QStringLiteral("G")).isEmpty());
    QVERIFY(m.createEmptyFolder(QStringLiteral("E")).isEmpty());
    QCOMPARE(rows(m), (QStringList{sid("a"), sid("b"), sid("c")}));
    m.setGroupingEnabled(true);
    QCOMPARE(rows(m), (QStringList{sid("a"), sid("b"), sid("c")}));
    QVERIFY(!m.createFolderFromMembers({sid("a"), sid("b")}, QStringLiteral("G")).isEmpty());
}

void TestFavoritesGroupedModel::enterFolderGoBackAndAVanishedFolder()
{
    Grouped g;
    FavoritesGroupedModel &m = g.model;
    g.store.setStoredArrangement({{folder("f1", {sid("a")})}, {fold("f1"), app("b")}});
    g.store.setMembers({sid("a"), sid("b")});
    QSignalSpy path(&m, &FavoritesGroupedModel::pathChanged);
    m.enterFolder(sid("f1"));
    QVERIFY(m.canGoBack());
    QCOMPARE(m.currentFolderName(), QStringLiteral("F"));
    QCOMPARE(rows(m), QStringList{sid("a")});
    // Another launcher ungroups it: back to the top level.
    g.store.setStoredArrangement({{}, {app("a"), app("b")}});
    QVERIFY(!m.canGoBack());
    QCOMPARE(rows(m), (QStringList{sid("a"), sid("b")}));
    QCOMPARE(path.count(), 2);
    m.enterFolder(sid("nope"));
    QVERIFY(!m.canGoBack());
}

void TestFavoritesGroupedModel::createFolderAnnouncesAUniqueId()
{
    Grouped g;
    FavoritesGroupedModel &m = g.model;
    g.store.setStoredArrangement({{}, {app("a"), app("b"), app("c")}});
    g.store.setMembers({sid("a"), sid("b"), sid("c")});
    QSignalSpy created(&m, &FavoritesGroupedModel::folderCreated);
    const QString one = m.createFolderFromMembers({sid("b"), sid("c")}, QStringLiteral("One"));
    const QString two = m.createEmptyFolder(QStringLiteral("Two"));
    QVERIFY(!one.isEmpty() && one != two);
    QCOMPARE(created.count(), 2);
    QCOMPARE(rows(m), (QStringList{sid("a"), QLatin1Char('[') + one + QLatin1Char(']'), QLatin1Char('[') + two + QLatin1Char(']')}));
}

void TestFavoritesGroupedModel::folderRowsListShownMembersOnly()
{
    Grouped g;
    FavoritesGroupedModel &m = g.model;
    g.store.setStoredArrangement({{folder("f1", {sid("a"), sid("gone")})}, {fold("f1")}});
    g.store.setMembers({sid("a")});
    QCOMPARE(m.folderMembers(sid("f1")), QStringList{sid("a")});
}

void TestFavoritesGroupedModel::folderOfMemberReadsTheLayout()
{
    Grouped g;
    FavoritesGroupedModel &m = g.model;
    g.store.setStoredArrangement({{folder("f1", {sid("a")})}, {fold("f1")}});
    g.store.setMembers({sid("a")});
    m.enterFolder(sid("f1"));
    // Inside the folder there is no folder row, but the layout knows.
    QCOMPARE(m.folderOfMember(sid("a")), sid("f1"));
    QCOMPARE(m.folderOfMember(sid("b")), QString());
}

void TestFavoritesGroupedModel::aMemberThatIsNoFavouriteIsInNoFolder()
{
    // QA 2026-12-14, QA1: "b" sits in f1, but its favourite link is gone
    // (unlinked in Kickoff, or the app was away during an update). It does
    // not show, so it is in no folder: "Add to Folder" offers f1 again.
    Grouped g;
    FavoritesGroupedModel &m = g.model;
    g.store.setStoredArrangement({{folder("f1", {sid("a"), sid("b")})}, {fold("f1")}});
    g.store.setMembers({sid("a")});
    QCOMPARE(m.folderOfMember(sid("a")), sid("f1"));
    QCOMPARE(m.folderOfMember(sid("b")), QString());
    m.enterFolder(sid("f1"));
    QCOMPARE(rows(m), QStringList{sid("a")});

    // Added to f1 again (the menu favourites it first): it shows there at
    // once, before KActivities answers, and is in f1.
    m.addToFolder(sid("f1"), sid("b"));
    QCOMPARE(m.folderOfMember(sid("b")), sid("f1"));
    QCOMPARE(rows(m), (QStringList{sid("a"), sid("b")}));
    // The link arrives: nothing moves.
    g.store.setMembers({sid("a"), sid("b")});
    QCOMPARE(rows(m), (QStringList{sid("a"), sid("b")}));
    QCOMPARE(m.folderOfMember(sid("b")), sid("f1"));
}

void TestFavoritesGroupedModel::aNewFolderFromInsideAFolderShowsAtTheTop()
{
    // QA 2026-12-14, QA3: folders do not nest. "New Folder" on a member of
    // the open folder makes a top-level folder of it - and the grid goes to
    // the top level to show it, instead of staying in the folder the member
    // silently left.
    Grouped g;
    FavoritesGroupedModel &m = g.model;
    g.store.setStoredArrangement({{folder("f1", {sid("a"), sid("b")})}, {fold("f1")}});
    g.store.setMembers({sid("a"), sid("b")});
    m.enterFolder(sid("f1"));
    QSignalSpy path(&m, &FavoritesGroupedModel::pathChanged);
    QSignalSpy created(&m, &FavoritesGroupedModel::folderCreated);
    const QString id = m.createFolderFromMembers({sid("b")}, sid("New"));
    QVERIFY(!m.canGoBack());
    QCOMPARE(m.currentPath(), QString());
    QCOMPARE(path.count(), 1);
    QCOMPARE(created.count(), 1);
    QCOMPARE(rows(m), (QStringList{sid("[f1]"), QLatin1Char('[') + id + QLatin1Char(']')}));
    QCOMPARE(m.folderOfMember(sid("b")), id);

    // From the top level nothing moves.
    path.clear();
    m.createFolderFromMembers({sid("a")}, sid("Other"));
    QCOMPARE(path.count(), 0);
}

void TestFavoritesGroupedModel::aHiddenFavouriteDoesNotShowButKeepsItsPlace()
{
    // QA 2026-12-14, QA11: "Hide Application" on a favourite left it in the
    // favourites. Hidden, it does not show - in a folder or at the top, nor
    // a jump action of it - and is in no folder; the layout is not touched,
    // so unhidden it is back in its place.
    Grouped g;
    FavoritesGroupedModel &m = g.model;
    QSignalSpy edited(&m, &FavoritesGroupedModel::layoutEdited);
    g.store.setStoredArrangement({{folder("f1", {sid("a"), sid("b")})}, {fold("f1"), app("c"), app("c.desktop?action=new"), app("d")}});
    g.store.setMembers({sid("a"), sid("b"), sid("c"), sid("c.desktop?action=new"), sid("d")});
    g.store.setHidden({sid("b"), sid("c"), sid("c.desktop")});
    QCOMPARE(rows(m), (QStringList{sid("[f1]"), sid("d")}));
    QCOMPARE(m.folderOfMember(sid("b")), QString());
    m.enterFolder(sid("f1"));
    QCOMPARE(rows(m), QStringList{sid("a")});
    m.goBack();

    g.store.setHidden({});
    QCOMPARE(rows(m), (QStringList{sid("[f1]"), sid("c"), sid("c.desktop?action=new"), sid("d")}));
    QCOMPARE(m.folderOfMember(sid("b")), sid("f1"));
    QCOMPARE(edited.count(), 0);
}

void TestFavoritesGroupedModel::favoriteFoldersPropertyFollowsTheGrid()
{
    // The "Add to Folder" menus read this property from QML: the folders in
    // the order they show, kept current.
    Grouped g;
    FavoritesGroupedModel &m = g.model;
    QSignalSpy changed(&m, &FavoritesGroupedModel::foldersChanged);
    g.store.setStoredArrangement({{folder("f1", {}, "One"), folder("f2", {}, "Two")}, {fold("f2"), fold("f1")}});
    const auto names = [&m]() {
        QStringList out;
        const QVariantList folders = m.property("favoriteFolders").toList();
        for (const QVariant &f : folders) {
            out.append(f.toMap().value(QStringLiteral("name")).toString());
        }
        return out;
    };
    QCOMPARE(names(), (QStringList{sid("Two"), sid("One")}));
    m.renameFolder(sid("f1"), QStringLiteral("Uno"));
    QCOMPARE(names(), (QStringList{sid("Two"), sid("Uno")}));
    QCOMPARE(changed.count(), 2);
}

void TestFavoritesGroupedModel::modelContractHolds()
{
    Grouped g;
    FavoritesGroupedModel &m = g.model;
    QAbstractItemModelTester tester(&m, QAbstractItemModelTester::FailureReportingMode::QtTest);
    g.store.setStoredArrangement({{folder("f1", {sid("a")})}, {app("b"), fold("f1")}});
    g.store.setMembers({sid("a"), sid("b"), sid("c")});
    QVERIFY(m.moveEntry(0, 2));
    QVERIFY(m.beginDrag(0));
    m.dragTo(2);
    m.dragTo(1);
    m.commitDrag();
    QVERIFY(m.beginDragNew(sid("n"), 0));
    m.dragTo(3);
    m.cancelDrag();
    m.setGroupingEnabled(false);
    m.setGroupingEnabled(true);
    m.ungroupFolder(sid("f1"));
}

// "Sort favourites alphabetically" sorts this model's rows (by name; an id
// that resolves to no app by the id itself), keeping every kind of favourite,
// and nothing moves while sorted (review 2026-12-14, A1-GLM).
void TestFavoritesGroupedModel::sortedAlphabeticallyKeepsEveryFavourite()
{
    Grouped g;
    FavoritesGroupedModel &m = g.model;
    g.store.setMembers({sid("c"), sid("preferred://browser"), sid("a")});
    m.setSortAlphabetically(true);
    QStringList order;
    for (int r = 0; r < m.rowCount(); ++r) {
        order.append(m.data(m.index(r, 0), AbstractGroupedModel::FavoriteIdRole).toString());
    }
    // Unresolved ids sort by the id: a, c, preferred://browser.
    QCOMPARE(order, (QStringList{QStringLiteral("applications:a"), QStringLiteral("applications:c"), QStringLiteral("preferred://browser")}));
    QVERIFY(!m.moveEntry(0, 1));
    m.setSortAlphabetically(false);
    QVERIFY(m.moveEntry(0, 1));
}

// The favourites sorted by name follow the app grid's name order - numbers
// by their value, case never first - not a second, plainer one (review
// 2026-12-14 second round, C3-DS).
void TestFavoritesGroupedModel::sortedAlphabeticallyAsTheAppGridSorts()
{
    Grouped g;
    FavoritesGroupedModel &m = g.model;
    g.store.setStoredArrangement(
        {{folder("f1", {sid("a")}, "App 10"), folder("f2", {sid("b")}, "App 2"), folder("f3", {sid("c")}, "app 3")}, {fold("f1"), fold("f2"), fold("f3")}});
    g.store.setMembers({sid("a"), sid("b"), sid("c")});
    m.setSortAlphabetically(true);
    QCOMPARE(rows(m), (QStringList{sid("[f2]"), sid("[f3]"), sid("[f1]")}));
}

// One id per favourite, whatever spelling comes in (#243): Dolphin drops a
// document as "file:///…", KActivities gives it back as the path; the
// folder held the one, the favourites the other, and the favourite showed
// outside its folder, the member nowhere.
void TestFavoritesGroupedModel::aDocumentInEitherSpellingIsOneFavourite()
{
    Grouped g;
    FavoritesGroupedModel &m = g.model;
    g.store.setStoredArrangement({{folder("f1", {})}, {fold("f1")}});
    g.store.setMembers({sid("/home/u/a.txt")});
    m.addToFolder(sid("f1"), sid("file:///home/u/a.txt"));
    QCOMPARE(m.folderMembers(sid("f1")), (QStringList{sid("/home/u/a.txt")}));
    QCOMPARE(rows(m), (QStringList{sid("[f1]")}));
    QCOMPARE(m.folderOfMember(sid("file:///home/u/a.txt")), sid("f1"));
}

// What two spellings already stored: one entry, in the first folder.
void TestFavoritesGroupedModel::aStoredLayoutWithTwoSpellingsIsOneEntry()
{
    Grouped g;
    FavoritesGroupedModel &m = g.model;
    g.store.setStoredArrangement(
        {{folder("f1", {sid("file:///home/u/a.txt"), sid("b")}), folder("f2", {sid("/home/u/a.txt")})}, {fold("f1"), fold("f2"), app("file:///home/u/a.txt")}});
    g.store.setMembers({sid("/home/u/a.txt"), sid("b")});
    QCOMPARE(m.folderMembers(sid("f1")), (QStringList{sid("/home/u/a.txt"), sid("b")}));
    QCOMPARE(m.folderMembers(sid("f2")), QStringList());
    QCOMPARE(rows(m), (QStringList{sid("[f1]"), sid("[f2]")}));
}

// An app is one favourite by its menu id, as KActivities stores it: a
// drop names it by its file, a jump-list or scheme spelling by more.
void TestFavoritesGroupedModel::anAppByAnotherNameIsTheSameFavourite()
{
    Grouped g;
    FavoritesGroupedModel &m = g.model;
    g.store.setMenuIdResolver([](const QString &storageId) {
        return storageId == QLatin1String("alias.desktop") ? QStringLiteral("real.desktop") : storageId;
    });
    g.store.setStoredArrangement({{folder("f1", {})}, {fold("f1"), app("real.desktop")}});
    g.store.setMembers({sid("real.desktop")});
    m.addToFolder(sid("f1"), sid("alias.desktop"));
    QCOMPARE(m.folderMembers(sid("f1")), (QStringList{sid("real.desktop")}));
    QCOMPARE(rows(m), (QStringList{sid("[f1]")}));
    QCOMPARE(m.folderOfMember(sid("applications:real.desktop")), sid("f1"));
}

void TestFavoritesGroupedModel::everyEditTakesEitherSpelling()
{
    Grouped g;
    FavoritesGroupedModel &m = g.model;
    g.store.setStoredArrangement({{}, {app("b")}});
    g.store.setMembers({sid("/home/u/a.txt"), sid("b")});
    const QString id = m.createFolderFromMembers({sid("file:///home/u/a.txt"), sid("/home/u/a.txt"), sid("b")});
    QCOMPARE(m.folderMembers(id), (QStringList{sid("/home/u/a.txt"), sid("b")}));
    m.removeFromFolder(id, sid("file:///home/u/a.txt"));
    QCOMPARE(m.folderMembers(id), (QStringList{sid("b")}));
    m.addToFolder(id, sid("file:///home/u/a.txt"));
    m.forgetApp(sid("file:///home/u/a.txt"));
    QCOMPARE(m.folderMembers(id), (QStringList{sid("b")}));
}

// KActivities may list an older entry in another spelling (a URL, the
// scheme): it is the member all the same.
void TestFavoritesGroupedModel::aFavouriteListedInAnOlderSpellingIsOne()
{
    Grouped g;
    FavoritesGroupedModel &m = g.model;
    g.store.setStoredArrangement({{folder("f1", {sid("/home/u/a.txt"), sid("b")})}, {fold("f1")}});
    g.store.setMembers({sid("file:///home/u/a.txt"), sid("applications:b")});
    QCOMPARE(m.folderMembers(sid("f1")), (QStringList{sid("/home/u/a.txt"), sid("b")}));
    QCOMPARE(rows(m), (QStringList{sid("[f1]")}));
}

// The file of a document favourite deleted: KActivities' list no longer
// has it (AppGridFavoritesModel hides a dead favourite, keeping its link).
// Its folder hides it and keeps its place; the file back - listed in any
// spelling - it is back in its folder.
void TestFavoritesGroupedModel::aDeletedFileIsHiddenAndKeepsItsPlace()
{
    Grouped g;
    FavoritesGroupedModel &m = g.model;
    g.store.setStoredArrangement({{folder("f1", {sid("/home/u/a.txt"), sid("b")})}, {fold("f1")}});
    g.store.setMembers({sid("/home/u/a.txt"), sid("b")});
    g.store.setMembers({sid("b")});
    QCOMPARE(m.folderMembers(sid("f1")), QStringList{sid("b")});
    QCOMPARE(m.layout().folders.at(0).members, (QStringList{sid("/home/u/a.txt"), sid("b")}));
    g.store.setMembers({sid("file:///home/u/a.txt"), sid("b")});
    QCOMPARE(m.folderMembers(sid("f1")), (QStringList{sid("/home/u/a.txt"), sid("b")}));
}

// A folder stays until the user dissolves it (owner's decision,
// 2026-12-18): its last member taken out, removed or unfavourited leaves
// it empty, not gone.
void TestFavoritesGroupedModel::aFolderStaysUntilTheUserDissolvesIt()
{
    Grouped g;
    FavoritesGroupedModel &m = g.model;
    g.store.setStoredArrangement({{folder("f1", {sid("a")}), folder("f2", {sid("b")}), folder("f3", {sid("c")})}, {fold("f1"), fold("f2"), fold("f3")}});
    g.store.setMembers({sid("a"), sid("b"), sid("c")});
    m.removeFromFolder(sid("f1"), sid("a"));
    m.forgetApp(sid("b"));
    g.store.setMembers({sid("a")}); // c unfavourited elsewhere
    QCOMPARE(rows(m), (QStringList{sid("[f1]"), sid("a"), sid("[f2]"), sid("[f3]")}));
    QCOMPARE(m.folderMembers(sid("f1")), QStringList());
    QCOMPARE(m.folderMembers(sid("f2")), QStringList());
    m.ungroupFolder(sid("f1"));
    QCOMPARE(rows(m), (QStringList{sid("a"), sid("[f2]"), sid("[f3]")}));
}

// QML's one way to change the favourites (#243): in any spelling, passed
// to the store - an add waits for KActivities after the arrangement and
// moves no favourite; a removal forgets the place.
void TestFavoritesGroupedModel::theFavouritesApiIsTheStores()
{
    Grouped g;
    FavoritesGroupedModel &m = g.model;
    g.store.setStoredArrangement({{}, {app("a"), app("b")}});
    g.store.setMembers({sid("a"), sid("b")});
    QVERIFY(m.isFavorite(sid("a")));
    QVERIFY(m.isFavorite(sid("applications:a")));
    m.addFavorites({sid("n"), sid("applications:a")});
    QCOMPARE(rows(m), (QStringList{sid("a"), sid("b"), sid("n")}));
    QVERIFY(!m.isFavorite(sid("n"))); // not before KActivities lists it
    g.store.setMembers({sid("a"), sid("b"), sid("n")});
    QVERIFY(m.isFavorite(sid("n")));
    m.removeFavorite(sid("applications:a"));
    QVERIFY(!m.isFavorite(sid("a")));
    QCOMPARE(rows(m), (QStringList{sid("b"), sid("n")}));
    QCOMPARE(m.layout().tokens, (QStringList{app("b"), app("n")}));
}

// Sorted by name, the folders come first, each group in name order - as
// a file manager lists them; #243 put a space before a folder's name for
// it.
void TestFavoritesGroupedModel::sortedAlphabeticallyFoldersFirst()
{
    Grouped g;
    FavoritesGroupedModel &m = g.model;
    g.store.setStoredArrangement({{folder("f1", {sid("c")}, "Zeta"), folder("f2", {sid("d")}, "Media")}, {app("a"), fold("f1"), app("b"), fold("f2")}});
    g.store.setMembers({sid("a"), sid("b"), sid("c"), sid("d")});
    m.setSortAlphabetically(true);
    QCOMPARE(rows(m), (QStringList{sid("[f2]"), sid("[f1]"), sid("a"), sid("b")}));
}

QTEST_GUILESS_MAIN(TestFavoritesGroupedModel)
#include "test_favoritesgroupedmodel.moc"
