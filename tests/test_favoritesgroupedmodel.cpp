/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Unit tests for FavoritesGroupedModel — the editable grouped model over the
    flat favourites list (issue #18). Pins the role contract exposed to the grid
    delegate and that mutations + flat-list pushes keep the model consistent.
*/

#include <QAbstractItemModelTester>
#include <QSignalSpy>
#include <QRegularExpression>
#include <QTest>

#include "favoritesgroupedmodel.h"

class TestFavoritesGroupedModel : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    // Every live move is checked against a rebuild (syncRowSources); a
    // divergence warns, and fails the test that caused it.
    void init()
    {
        QTest::failOnWarning(QRegularExpression(QStringLiteral("diverged")));
    }

    void isEditable();
    void flatFavouritesBecomeAppRows();
    void appRowExposesFavoriteId();
    void rowsServeTheirAppFields();
    void createFolderProducesFolderRow();
    void folderRowExposesMembers();
    void removeFromFolderEmitsAndUngroups();
    void createFolderFromMembersGroupsAll();
    void ungroupFolderFreesMembers();
    void moveRowReordersLayout();
    void heldDragSavesOnceOnRelease();
    void storedOrderSurvivesAStartBeforeTheFavourites();
    void storedOrderSurvivesFavouritesArrivingInBatches();
    void addToFolderAdoptsNonFavourite();
    void folderMemberSurvivesStaleFavouritesPush();
    void layoutSurvivesReloadById();
    void enterFolderShowsMembersThenGoBack();
    void moveRowInFolderReordersMembers();
    void emptyingOpenFolderExitsToTop();
    void indexOfFolderAndApp();
    void addLooseFavoriteIsImmediateAndIdempotent();
    void uninstalledFolderMemberHiddenButKept();
    void groupingOffFoldsFoldersInPlace();
    void groupingOffMoveRowMovesTheDraggedApp();
    void groupingOffMoveRowIgnoresExpandedMembers();
    void moveRowInFolderSkipsHiddenMembers();
    void folderOfMemberFromInsideTheFolder();
};

namespace
{
// The FavoriteId of every visible row, top to bottom.
QStringList rowIds(const FavoritesGroupedModel &m)
{
    QStringList ids;
    for (int i = 0; i < m.rowCount(); ++i) {
        ids.append(m.data(m.index(i), AbstractGroupedModel::FavoriteIdRole).toString());
    }
    return ids;
}

QString fav(const char *sid)
{
    return QStringLiteral("applications:") + QLatin1String(sid);
}
}

void TestFavoritesGroupedModel::isEditable()
{
    FavoritesGroupedModel m;
    QVERIFY(m.isEditable());
}

void TestFavoritesGroupedModel::flatFavouritesBecomeAppRows()
{
    FavoritesGroupedModel m;
    m.setFlatFavorites({QStringLiteral("a.desktop"), QStringLiteral("b.desktop")});
    QCOMPARE(m.rowCount(), 2);
    QCOMPARE(m.data(m.index(0), AbstractGroupedModel::EntryTypeRole).toInt(), int(AbstractGroupedModel::App));
}

void TestFavoritesGroupedModel::appRowExposesFavoriteId()
{
    FavoritesGroupedModel m;
    m.setFlatFavorites({QStringLiteral("a.desktop")});
    QCOMPARE(m.data(m.index(0), AbstractGroupedModel::FavoriteIdRole).toString(), QStringLiteral("applications:a.desktop"));
}

// App rows serve the app's fields under the app model's role names, and a
// folder row its members' icons; an id nothing resolves to gives empty fields.
void TestFavoritesGroupedModel::rowsServeTheirAppFields()
{
    FavoritesGroupedModel m;
    m.setFlatFavorites({QStringLiteral("appgrid-test-missing.desktop")});
    const QModelIndex app = m.index(0);
    QCOMPARE(m.data(app, AbstractGroupedModel::StorageIdRole).toString(), QStringLiteral("appgrid-test-missing.desktop"));
    QVERIFY(m.data(app, AbstractGroupedModel::NameRole).toString().isEmpty());
    QVERIFY(m.data(app, AbstractGroupedModel::MemberIconsRole).toStringList().isEmpty());
    const auto roles = m.roleNames();
    for (const char *name : {"name", "iconName", "genericName", "comment", "desktopFile", "storageId", "installSource", "memberIcons"}) {
        QVERIFY2(roles.values().contains(QByteArray(name)), name);
    }

    m.setFlatFavorites({QStringLiteral("a.desktop"), QStringLiteral("b.desktop")});
    const int folderRow = m.indexOfFolder(m.createFolder(QStringLiteral("a.desktop"), QStringLiteral("b.desktop")));
    QVERIFY(folderRow >= 0);
    const QModelIndex folder = m.index(folderRow);
    QCOMPARE(m.data(folder, AbstractGroupedModel::MemberIconsRole).toStringList().size(), 2);
    QVERIFY(m.data(folder, AbstractGroupedModel::StorageIdRole).toString().isEmpty());
    QVERIFY(m.data(folder, AbstractGroupedModel::NameRole).isNull());
}

void TestFavoritesGroupedModel::createFolderProducesFolderRow()
{
    FavoritesGroupedModel m;
    m.setFlatFavorites({QStringLiteral("a.desktop"), QStringLiteral("b.desktop"), QStringLiteral("c.desktop")});
    const QString id = m.createFolder(QStringLiteral("a.desktop"), QStringLiteral("b.desktop"), QStringLiteral("Work"));
    QVERIFY(!id.isEmpty());
    // One folder row (a+b) plus the loose c → 2 rows.
    QCOMPARE(m.rowCount(), 2);
    QCOMPARE(m.data(m.index(0), AbstractGroupedModel::EntryTypeRole).toInt(), int(AbstractGroupedModel::Folder));
    QCOMPARE(m.data(m.index(0), Qt::DisplayRole).toString(), QStringLiteral("Work"));
}

void TestFavoritesGroupedModel::folderRowExposesMembers()
{
    FavoritesGroupedModel m;
    m.setFlatFavorites({QStringLiteral("a.desktop"), QStringLiteral("b.desktop")});
    const QString id = m.createFolder(QStringLiteral("a.desktop"), QStringLiteral("b.desktop"));
    QCOMPARE(m.data(m.index(0), AbstractGroupedModel::MemberCountRole).toInt(), 2);
    QCOMPARE(m.folderMembers(id), QStringList({QStringLiteral("a.desktop"), QStringLiteral("b.desktop")}));
}

void TestFavoritesGroupedModel::removeFromFolderEmitsAndUngroups()
{
    FavoritesGroupedModel m;
    m.setFlatFavorites({QStringLiteral("a.desktop"), QStringLiteral("b.desktop"), QStringLiteral("c.desktop")});
    const QString id = m.createFolder(QStringLiteral("a.desktop"), QStringLiteral("b.desktop"));
    m.addToFolder(id, QStringLiteral("c.desktop"));
    QSignalSpy spy(&m, &FavoritesGroupedModel::foldersChanged);
    m.removeFromFolder(id, QStringLiteral("c.desktop"));
    QCOMPARE(spy.count(), 1);
    QCOMPARE(m.folderMembers(id), QStringList({QStringLiteral("a.desktop"), QStringLiteral("b.desktop")}));
}

void TestFavoritesGroupedModel::createFolderFromMembersGroupsAll()
{
    FavoritesGroupedModel m;
    m.setFlatFavorites({QStringLiteral("a.desktop"), QStringLiteral("b.desktop"), QStringLiteral("c.desktop")});
    const QString id =
        m.createFolderFromMembers({QStringLiteral("a.desktop"), QStringLiteral("b.desktop"), QStringLiteral("c.desktop")}, QStringLiteral("All"));
    QCOMPARE(m.rowCount(), 1); // one folder, no loose apps
    QCOMPARE(m.folderMembers(id).size(), 3);
}

void TestFavoritesGroupedModel::ungroupFolderFreesMembers()
{
    FavoritesGroupedModel m;
    m.setFlatFavorites({QStringLiteral("a.desktop"), QStringLiteral("b.desktop")});
    const QString id = m.createFolder(QStringLiteral("a.desktop"), QStringLiteral("b.desktop"));
    QCOMPARE(m.rowCount(), 1);
    m.ungroupFolder(id);
    // Folder gone; both apps back as loose favourites.
    QCOMPARE(m.rowCount(), 2);
    QVERIFY(m.folderMembers(id).isEmpty());
    QCOMPARE(m.data(m.index(0), AbstractGroupedModel::EntryTypeRole).toInt(), int(AbstractGroupedModel::App));
}

void TestFavoritesGroupedModel::moveRowReordersLayout()
{
    FavoritesGroupedModel m;
    m.setFlatFavorites({QStringLiteral("a.desktop"), QStringLiteral("b.desktop"), QStringLiteral("c.desktop")});
    m.moveRow(0, 2); // a → end
    QCOMPARE(m.favoriteLayout(), QStringList({QStringLiteral("app:b.desktop"), QStringLiteral("app:c.desktop"), QStringLiteral("app:a.desktop")}));
    QCOMPARE(m.data(m.index(2), AbstractGroupedModel::FavoriteIdRole).toString(), QStringLiteral("applications:a.desktop"));
}

// A live drag reorders the rows at every step but saves only the order it
// ends with; a drag cut short (never released) saves nothing.
void TestFavoritesGroupedModel::heldDragSavesOnceOnRelease()
{
    FavoritesGroupedModel m;
    m.setFlatFavorites({QStringLiteral("a.desktop"), QStringLiteral("b.desktop"), QStringLiteral("c.desktop")});
    QSignalSpy saves(&m, &FavoritesGroupedModel::layoutPersistRequested);
    m.holdPersist();
    m.moveRow(0, 1);
    m.moveRow(1, 2);
    QCOMPARE(saves.count(), 0);
    QCOMPARE(m.favoriteLayout().last(), QStringLiteral("app:a.desktop")); // rows did move
    m.releasePersist();
    QCOMPARE(saves.count(), 1);
    m.releasePersist(); // idempotent
    QCOMPARE(saves.count(), 1);
    m.moveRow(0, 1); // not held: saves at once
    QCOMPARE(saves.count(), 2);
}

void TestFavoritesGroupedModel::addToFolderAdoptsNonFavourite()
{
    // Adding an app the model doesn't yet know as a favourite (the UI favourites
    // it in the same step) must keep it in the folder, not drop it on reconcile.
    FavoritesGroupedModel m;
    m.setFlatFavorites({QStringLiteral("a.desktop"), QStringLiteral("b.desktop")});
    const QString id = m.createFolder(QStringLiteral("a.desktop"), QStringLiteral("b.desktop"));
    m.addToFolder(id, QStringLiteral("c.desktop")); // c not in the flat list yet
    QCOMPARE(m.folderMembers(id), QStringList({QStringLiteral("a.desktop"), QStringLiteral("b.desktop"), QStringLiteral("c.desktop")}));
}

void TestFavoritesGroupedModel::folderMemberSurvivesStaleFavouritesPush()
{
    // The UI favourites c then groups it, but a flat-favourites push (this or
    // another instance, KAStats lagging) omits c. Folder membership doesn't track
    // favourite status, so c must stay in the folder rather than reappear as a
    // loose favourite (#18).
    FavoritesGroupedModel m;
    m.setFlatFavorites({QStringLiteral("a.desktop"), QStringLiteral("b.desktop")});
    const QString id = m.createFolder(QStringLiteral("a.desktop"), QStringLiteral("b.desktop"));
    m.addToFolder(id, QStringLiteral("c.desktop"));

    // Stale push (c not in the flat list) — c must NOT be dropped or go loose.
    m.setFlatFavorites({QStringLiteral("a.desktop"), QStringLiteral("b.desktop")});
    QCOMPARE(m.folderMembers(id), QStringList({QStringLiteral("a.desktop"), QStringLiteral("b.desktop"), QStringLiteral("c.desktop")}));
    QCOMPARE(m.favoriteLayout(), QStringList{QStringLiteral("folder:") + id});

    // Only an explicit remove takes c out of the folder, not favourite churn.
    m.removeFromFolder(id, QStringLiteral("c.desktop"));
    QCOMPARE(m.folderMembers(id), QStringList({QStringLiteral("a.desktop"), QStringLiteral("b.desktop")}));
}

void TestFavoritesGroupedModel::layoutSurvivesReloadById()
{
    // Folders + layout round-trip through the QVariant/StringList properties
    // (what LaunchStateStore persists), keeping the stable id.
    FavoritesGroupedModel src;
    src.setFlatFavorites({QStringLiteral("a.desktop"), QStringLiteral("b.desktop")});
    const QString id = src.createFolder(QStringLiteral("a.desktop"), QStringLiteral("b.desktop"), QStringLiteral("Games"));

    FavoritesGroupedModel restored;
    restored.setFlatFavorites({QStringLiteral("a.desktop"), QStringLiteral("b.desktop")});
    restored.setFavoriteFolders(src.favoriteFolders());
    restored.setFavoriteLayout(src.favoriteLayout());
    QCOMPARE(restored.folderMembers(id), QStringList({QStringLiteral("a.desktop"), QStringLiteral("b.desktop")}));
    QCOMPARE(restored.data(restored.index(0), Qt::DisplayRole).toString(), QStringLiteral("Games"));
}

void TestFavoritesGroupedModel::enterFolderShowsMembersThenGoBack()
{
    FavoritesGroupedModel m;
    m.setFlatFavorites({QStringLiteral("a.desktop"), QStringLiteral("b.desktop"), QStringLiteral("c.desktop")});
    const QString id = m.createFolder(QStringLiteral("a.desktop"), QStringLiteral("b.desktop"), QStringLiteral("Work"));

    // Top level: the folder row + the loose app.
    QVERIFY(!m.canGoBack());
    QCOMPARE(m.rowCount(), 2);

    QSignalSpy pathSpy(&m, &FavoritesGroupedModel::pathChanged);
    m.enterFolder(id);
    QCOMPARE(pathSpy.count(), 1);
    QVERIFY(m.canGoBack());
    QCOMPARE(m.currentFolderName(), QStringLiteral("Work"));
    // Inside: the two members as app rows.
    QCOMPARE(m.rowCount(), 2);
    QCOMPARE(m.data(m.index(0), AbstractGroupedModel::EntryTypeRole).toInt(), int(AbstractGroupedModel::App));
    QCOMPARE(m.data(m.index(0), AbstractGroupedModel::FavoriteIdRole).toString(), QStringLiteral("applications:a.desktop"));

    m.goBack();
    QVERIFY(!m.canGoBack());
    QCOMPARE(m.rowCount(), 2); // folder + loose app again
}

void TestFavoritesGroupedModel::moveRowInFolderReordersMembers()
{
    FavoritesGroupedModel m;
    m.setFlatFavorites({QStringLiteral("a.desktop"), QStringLiteral("b.desktop"), QStringLiteral("c.desktop")});
    const QString id = m.createFolderFromMembers({QStringLiteral("a.desktop"), QStringLiteral("b.desktop"), QStringLiteral("c.desktop")});

    m.enterFolder(id);
    m.moveRow(0, 2); // a -> end
    m.goBack(); // folderMembers reads the top-level folder row
    QCOMPARE(m.folderMembers(id), QStringList({QStringLiteral("b.desktop"), QStringLiteral("c.desktop"), QStringLiteral("a.desktop")}));
}

void TestFavoritesGroupedModel::emptyingOpenFolderExitsToTop()
{
    FavoritesGroupedModel m;
    m.setFlatFavorites({QStringLiteral("a.desktop"), QStringLiteral("b.desktop")});
    const QString id = m.createFolder(QStringLiteral("a.desktop"), QStringLiteral("b.desktop"));

    m.enterFolder(id);
    QVERIFY(m.canGoBack());
    // Removing members until the folder dissolves should drop us back to the top.
    m.removeFromFolder(id, QStringLiteral("a.desktop"));
    m.removeFromFolder(id, QStringLiteral("b.desktop"));
    QVERIFY(!m.canGoBack());
    QCOMPARE(m.currentPath(), QString());
}

void TestFavoritesGroupedModel::indexOfFolderAndApp()
{
    // The shared lookups used by the drill views (re-select on back, reorder).
    FavoritesGroupedModel m;
    m.setFlatFavorites({QStringLiteral("a.desktop"), QStringLiteral("b.desktop"), QStringLiteral("c.desktop")});
    const QString id = m.createFolder(QStringLiteral("a.desktop"), QStringLiteral("b.desktop"), QStringLiteral("Work"));

    // Top level: folder row + the loose app.
    QCOMPARE(m.indexOfFolder(id), 0);
    QCOMPARE(m.indexOfApp(QStringLiteral("applications:c.desktop")), 1);
    QCOMPARE(m.indexOfFolder(QStringLiteral("nope")), -1);
    QCOMPARE(m.indexOfApp(QStringLiteral("applications:a.desktop")), -1); // grouped, not loose
}

void TestFavoritesGroupedModel::addLooseFavoriteIsImmediateAndIdempotent()
{
    FavoritesGroupedModel m;
    m.setFlatFavorites({QStringLiteral("a.desktop")});
    QCOMPARE(m.rowCount(), 1);

    // Optimistic add shows the row synchronously (no KAStats round-trip).
    m.addLooseFavorite(QStringLiteral("b.desktop"));
    QCOMPARE(m.rowCount(), 2);
    QCOMPARE(m.indexOfApp(QStringLiteral("applications:b.desktop")), 1);

    // An explicit index drops it at that slot (under the cursor), not the end.
    m.addLooseFavorite(QStringLiteral("c.desktop"), 0);
    QCOMPARE(m.indexOfApp(QStringLiteral("applications:c.desktop")), 0);
    m.removeLooseFavorite(QStringLiteral("c.desktop"));

    // The real KAStats push carrying the same id is a no-op (idempotent).
    m.setFlatFavorites({QStringLiteral("a.desktop"), QStringLiteral("b.desktop")});
    QCOMPARE(m.rowCount(), 2);

    // Rollback removes it again.
    m.removeLooseFavorite(QStringLiteral("b.desktop"));
    QCOMPARE(m.indexOfApp(QStringLiteral("applications:b.desktop")), -1);
}

void TestFavoritesGroupedModel::uninstalledFolderMemberHiddenButKept()
{
    // A folder of three installed, favourited apps.
    FavoritesGroupedModel m;
    m.setKnownApps({QStringLiteral("a.desktop"), QStringLiteral("b.desktop"), QStringLiteral("c.desktop")});
    m.setFlatFavorites({QStringLiteral("a.desktop"), QStringLiteral("b.desktop"), QStringLiteral("c.desktop")});
    const QString id = m.createFolder(QStringLiteral("a.desktop"), QStringLiteral("b.desktop"));
    m.addToFolder(id, QStringLiteral("c.desktop"));
    QCOMPARE(m.folderMembers(id), QStringList({QStringLiteral("a.desktop"), QStringLiteral("b.desktop"), QStringLiteral("c.desktop")}));

    // b is uninstalled: gone from the installed set and the favourites list.
    m.setKnownApps({QStringLiteral("a.desktop"), QStringLiteral("c.desktop")});
    m.setFlatFavorites({QStringLiteral("a.desktop"), QStringLiteral("c.desktop")});
    // Hidden from the preview (the folder row's members) ...
    QCOMPARE(m.folderMembers(id), QStringList({QStringLiteral("a.desktop"), QStringLiteral("c.desktop")}));
    // ... and from the drilled-in rows.
    m.enterFolder(id);
    QCOMPARE(m.rowCount(), 2);
    m.goBack();
    // ... but kept persisted (so a reinstall restores it).
    QCOMPARE(m.favoriteFolders().first().toMap().value(QStringLiteral("members")).toStringList(),
             QStringList({QStringLiteral("a.desktop"), QStringLiteral("b.desktop"), QStringLiteral("c.desktop")}));

    // c is still installed but momentarily absent from this instance's flat list
    // (a cross-process favourite change): it stays visible via the installed set.
    m.setFlatFavorites({QStringLiteral("a.desktop")});
    QCOMPARE(m.folderMembers(id), QStringList({QStringLiteral("a.desktop"), QStringLiteral("c.desktop")}));

    // Reinstalling b restores it — the layout kept it all along.
    m.setKnownApps({QStringLiteral("a.desktop"), QStringLiteral("b.desktop"), QStringLiteral("c.desktop")});
    m.setFlatFavorites({QStringLiteral("a.desktop"), QStringLiteral("b.desktop"), QStringLiteral("c.desktop")});
    QCOMPARE(m.folderMembers(id), QStringList({QStringLiteral("a.desktop"), QStringLiteral("b.desktop"), QStringLiteral("c.desktop")}));
}

void TestFavoritesGroupedModel::groupingOffFoldsFoldersInPlace()
{
    // Layout: a folder of a+b (anchored at a's slot), then loose c and d.
    FavoritesGroupedModel m;
    m.setKnownApps({QStringLiteral("a.desktop"), QStringLiteral("b.desktop"), QStringLiteral("c.desktop"), QStringLiteral("d.desktop")});
    m.setFlatFavorites({QStringLiteral("a.desktop"), QStringLiteral("b.desktop"), QStringLiteral("c.desktop"), QStringLiteral("d.desktop")});
    m.createFolder(QStringLiteral("a.desktop"), QStringLiteral("b.desktop"));

    // Grouping on (default): folder tile + c + d.
    QVERIFY(m.groupingEnabled());
    QCOMPARE(m.rowCount(), 3);
    QCOMPARE(m.data(m.index(0), AbstractGroupedModel::EntryTypeRole).toInt(), int(AbstractGroupedModel::Folder));

    // Grouping off: the folder folds out where it sits — a, b, c, d as app rows,
    // same order, no reshuffle.
    m.setGroupingEnabled(false);
    QCOMPARE(m.rowCount(), 4);
    const QStringList expected{QStringLiteral("applications:a.desktop"),
                               QStringLiteral("applications:b.desktop"),
                               QStringLiteral("applications:c.desktop"),
                               QStringLiteral("applications:d.desktop")};
    for (int i = 0; i < 4; ++i) {
        QCOMPARE(m.data(m.index(i), AbstractGroupedModel::EntryTypeRole).toInt(), int(AbstractGroupedModel::App));
        QCOMPARE(m.data(m.index(i), AbstractGroupedModel::FavoriteIdRole).toString(), expected.at(i));
    }

    // Toggling back collapses the folder in place again.
    m.setGroupingEnabled(true);
    QCOMPARE(m.rowCount(), 3);
    QCOMPARE(m.data(m.index(0), AbstractGroupedModel::EntryTypeRole).toInt(), int(AbstractGroupedModel::Folder));
}

// Grouping off folds a folder out into its members, so visible rows are not
// layout tokens. A drag passes visible rows; moving loose d before loose c must
// move d, and the view must still match the layout after a full rebuild.
void TestFavoritesGroupedModel::groupingOffMoveRowMovesTheDraggedApp()
{
    FavoritesGroupedModel m;
    QAbstractItemModelTester tester(&m, QAbstractItemModelTester::FailureReportingMode::QtTest);
    m.setKnownApps({QStringLiteral("a.desktop"), QStringLiteral("b.desktop"), QStringLiteral("c.desktop"), QStringLiteral("d.desktop")});
    m.setFlatFavorites({QStringLiteral("a.desktop"), QStringLiteral("b.desktop"), QStringLiteral("c.desktop"), QStringLiteral("d.desktop")});
    m.createFolder(QStringLiteral("a.desktop"), QStringLiteral("b.desktop"));
    m.setGroupingEnabled(false);
    QCOMPARE(rowIds(m), QStringList({fav("a.desktop"), fav("b.desktop"), fav("c.desktop"), fav("d.desktop")}));

    m.moveRow(3, 2); // d before c
    const QStringList expected{fav("a.desktop"), fav("b.desktop"), fav("d.desktop"), fav("c.desktop")};
    QCOMPARE(rowIds(m), expected);
    QCOMPARE(m.favoriteLayout().mid(1), QStringList({QStringLiteral("app:d.desktop"), QStringLiteral("app:c.desktop")}));

    m.moveRow(2, 3); // and back
    QCOMPARE(rowIds(m), QStringList({fav("a.desktop"), fav("b.desktop"), fav("c.desktop"), fav("d.desktop")}));

    // A rebuild from the layout must show exactly what the live moves showed.
    m.moveRow(3, 2);
    m.setGroupingEnabled(true);
    m.setGroupingEnabled(false);
    QCOMPARE(rowIds(m), expected);
}

// With grouping off a folder's members are not top-level entries: dragging one,
// or dropping onto one, must not move anything (it used to move whatever layout
// token shared the row number).
void TestFavoritesGroupedModel::groupingOffMoveRowIgnoresExpandedMembers()
{
    FavoritesGroupedModel m;
    QAbstractItemModelTester tester(&m, QAbstractItemModelTester::FailureReportingMode::QtTest);
    m.setKnownApps({QStringLiteral("a.desktop"), QStringLiteral("b.desktop"), QStringLiteral("c.desktop")});
    m.setFlatFavorites({QStringLiteral("a.desktop"), QStringLiteral("b.desktop"), QStringLiteral("c.desktop")});
    m.createFolder(QStringLiteral("a.desktop"), QStringLiteral("b.desktop"));
    m.setGroupingEnabled(false);
    const QStringList layout = m.favoriteLayout();
    const QStringList rows = rowIds(m);

    m.moveRow(1, 2); // folder member b onto loose c
    m.moveRow(2, 0); // loose c onto folder member a
    QCOMPARE(m.favoriteLayout(), layout);
    QCOMPARE(rowIds(m), rows);
}

// Inside a folder, an uninstalled member is hidden but kept in the layout, so
// visible rows are not member indices. Moving visible c before visible a must
// move c, not the hidden b.
void TestFavoritesGroupedModel::moveRowInFolderSkipsHiddenMembers()
{
    FavoritesGroupedModel m;
    QAbstractItemModelTester tester(&m, QAbstractItemModelTester::FailureReportingMode::QtTest);
    m.setKnownApps({QStringLiteral("a.desktop"), QStringLiteral("b.desktop"), QStringLiteral("c.desktop")});
    m.setFlatFavorites({QStringLiteral("a.desktop"), QStringLiteral("b.desktop"), QStringLiteral("c.desktop")});
    const QString id = m.createFolderFromMembers({QStringLiteral("a.desktop"), QStringLiteral("b.desktop"), QStringLiteral("c.desktop")});
    m.setKnownApps({QStringLiteral("a.desktop"), QStringLiteral("c.desktop")});
    m.setFlatFavorites({QStringLiteral("a.desktop"), QStringLiteral("c.desktop")});

    m.enterFolder(id);
    QCOMPARE(rowIds(m), QStringList({fav("a.desktop"), fav("c.desktop")}));
    m.moveRow(1, 0); // c before a
    QCOMPARE(rowIds(m), QStringList({fav("c.desktop"), fav("a.desktop")}));

    // Re-entering rebuilds from the layout: same rows, and b is still kept.
    m.goBack();
    m.enterFolder(id);
    QCOMPARE(rowIds(m), QStringList({fav("c.desktop"), fav("a.desktop")}));
    m.goBack();
    QCOMPARE(m.favoriteFolders().first().toMap().value(QStringLiteral("members")).toStringList(),
             QStringList({QStringLiteral("c.desktop"), QStringLiteral("a.desktop"), QStringLiteral("b.desktop")}));
}

// "Remove from Favorites" pulls the app out of its folder via
// folderOfMember(). Inside the open folder, and with grouping off, the rows
// are the members themselves - the folder must still be found.
void TestFavoritesGroupedModel::folderOfMemberFromInsideTheFolder()
{
    FavoritesGroupedModel m;
    m.setKnownApps({QStringLiteral("a.desktop"), QStringLiteral("b.desktop"), QStringLiteral("c.desktop")});
    m.setFlatFavorites({QStringLiteral("a.desktop"), QStringLiteral("b.desktop"), QStringLiteral("c.desktop")});
    const QString id = m.createFolder(QStringLiteral("a.desktop"), QStringLiteral("b.desktop"), QStringLiteral("Work"));
    QCOMPARE(m.folderOfMember(QStringLiteral("a.desktop")), id);

    m.enterFolder(id);
    QCOMPARE(m.folderOfMember(QStringLiteral("a.desktop")), id);
    QCOMPARE(m.folderOfMember(QStringLiteral("c.desktop")), QString());
    m.goBack();

    m.setGroupingEnabled(false);
    QCOMPARE(m.folderOfMember(QStringLiteral("b.desktop")), id);
}

// At start the stored layout arrives before KActivities has listed the
// favourites: the order the user arranged - an app between two folders -
// must still be there once they arrive.
void TestFavoritesGroupedModel::storedOrderSurvivesAStartBeforeTheFavourites()
{
    const QStringList stored{QStringLiteral("folder:f1"), QStringLiteral("app:b.desktop"), QStringLiteral("folder:f2"), QStringLiteral("app:a.desktop")};
    FavoritesGroupedModel m;
    m.setFavoriteFolders(QVariantList{
        QVariantMap{{QStringLiteral("id"), QStringLiteral("f1")}, {QStringLiteral("name"), QStringLiteral("One")}, {QStringLiteral("members"), QStringList{QStringLiteral("c.desktop")}}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("f2")}, {QStringLiteral("name"), QStringLiteral("Two")}, {QStringLiteral("members"), QStringList{QStringLiteral("d.desktop")}}},
    });
    m.setFavoriteLayout(stored);
    QSignalSpy saves(&m, &FavoritesGroupedModel::layoutPersistRequested);
    m.setFlatFavorites({QStringLiteral("a.desktop"), QStringLiteral("b.desktop"), QStringLiteral("c.desktop"), QStringLiteral("d.desktop")});
    QCOMPARE(m.favoriteLayout(), stored);
    QCOMPARE(saves.count(), 0);
}

// KActivities lists the favourites in batches after a start: an app placed
// between two folders must keep its place when an earlier batch lacks it.
void TestFavoritesGroupedModel::storedOrderSurvivesFavouritesArrivingInBatches()
{
    const QStringList stored{QStringLiteral("folder:f1"), QStringLiteral("app:b.desktop"), QStringLiteral("folder:f2"), QStringLiteral("app:a.desktop")};
    FavoritesGroupedModel m;
    m.setFavoriteFolders(QVariantList{
        QVariantMap{{QStringLiteral("id"), QStringLiteral("f1")}, {QStringLiteral("name"), QStringLiteral("One")}, {QStringLiteral("members"), QStringList{QStringLiteral("c.desktop")}}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("f2")}, {QStringLiteral("name"), QStringLiteral("Two")}, {QStringLiteral("members"), QStringList{QStringLiteral("d.desktop")}}},
    });
    m.setFavoriteLayout(stored);
    m.setFlatFavorites({QStringLiteral("a.desktop"), QStringLiteral("c.desktop")});
    m.setFlatFavorites({QStringLiteral("a.desktop"), QStringLiteral("c.desktop"), QStringLiteral("d.desktop")});
    m.setFlatFavorites({QStringLiteral("a.desktop"), QStringLiteral("b.desktop"), QStringLiteral("c.desktop"), QStringLiteral("d.desktop")});
    QCOMPARE(m.favoriteLayout(), stored);
}

QTEST_GUILESS_MAIN(TestFavoritesGroupedModel)
#include "test_favoritesgroupedmodel.moc"
