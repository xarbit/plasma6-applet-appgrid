/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "apps/abstractgroupedmodel.h"
#include "menu/menutree.h"
#include "menu/menutreemodel.h"

#include <QAbstractItemModelTester>
#include <QSignalSpy>
#include <QTest>

using namespace MenuTree;

namespace
{
RawFolder folder(const QString &relPath, const QString &name)
{
    return RawFolder{relPath, name, QStringLiteral("folder")};
}
RawApp app(const QString &folderRelPath, const QString &storageId)
{
    return RawApp{folderRelPath, AppLeaf{storageId, storageId}};
}

// A small two-deep menu:
//   (root)        -> rootapp.desktop
//   Education/     -> edu.desktop
//   Education/Science/ -> sci1.desktop, sci2.desktop
Node sampleTree()
{
    const QList<RawFolder> folders = {
        folder(QStringLiteral("Education/"), QStringLiteral("Education")),
        // Deliberately list the child before the parent to prove depth-ordering.
        folder(QStringLiteral("Education/Science/"), QStringLiteral("Science")),
    };
    const QList<RawApp> apps = {
        app(QString(), QStringLiteral("rootapp.desktop")),
        app(QStringLiteral("Education/"), QStringLiteral("edu.desktop")),
        app(QStringLiteral("Education/Science/"), QStringLiteral("sci1.desktop")),
        app(QStringLiteral("Education/Science/"), QStringLiteral("sci2.desktop")),
    };
    return build(folders, apps);
}
}

class TestMenuTree : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void parentPath_strips_one_level();
    void build_nests_regardless_of_input_order();
    void build_keeps_orphans_and_unknown_apps();
    void build_keeps_the_directory_files();
    void edits_move_an_app_in_the_tree();
    void edits_move_a_folder_in_the_tree();
    void previewMembers_gathers_subtree_capped();
    void model_lists_current_level();
    void model_navigates_in_and_out();
    void model_ignores_unknown_folder();
    void model_trail_goes_to_any_level();
    void model_rootPath_floors_navigation();
    void model_enterFolder_tolerates_missing_slash();
    void model_folderAppIds_lists_direct_apps();
    void model_hideEmpty_drops_empty_folders();
    void model_is_not_editable();
    void model_showRootApps_lists_only_the_root_apps();
    void model_aFolderTheRootAppsJoinShowsThem();
    void model_rebuild_keeps_the_open_folder();
    void model_hidden_apps_leave_rows_previews_and_launches();
};

void TestMenuTree::parentPath_strips_one_level()
{
    QCOMPARE(MenuTree::parentPath(QStringLiteral("Education/Science/")), QStringLiteral("Education/"));
    QCOMPARE(MenuTree::parentPath(QStringLiteral("Education/")), QString());
    // Tolerates a missing trailing slash.
    QCOMPARE(MenuTree::parentPath(QStringLiteral("Education/Science")), QStringLiteral("Education/"));
    QCOMPARE(MenuTree::parentPath(QString()), QString());
}

void TestMenuTree::build_nests_regardless_of_input_order()
{
    const Node root = sampleTree();

    const Node *edu = findNode(root, QStringLiteral("Education/"));
    QVERIFY(edu);
    QCOMPARE(edu->name, QStringLiteral("Education"));
    QCOMPARE(edu->folders.size(), size_t(1));
    QCOMPARE(edu->apps.size(), size_t(1));
    QCOMPARE(edu->apps.front().storageId, QStringLiteral("edu.desktop"));

    const Node *sci = findNode(root, QStringLiteral("Education/Science/"));
    QVERIFY(sci);
    QCOMPARE(sci->name, QStringLiteral("Science"));
    QCOMPARE(sci->apps.size(), size_t(2));

    // Root carries its own app and exactly the one top-level folder.
    QCOMPARE(root.folders.size(), size_t(1));
    QCOMPARE(root.apps.size(), size_t(1));
}

void TestMenuTree::build_keeps_orphans_and_unknown_apps()
{
    // A folder whose parent isn't present and an app pointing at a missing
    // folder both fall back to the root rather than vanishing.
    const QList<RawFolder> folders = {folder(QStringLiteral("Ghost/Child/"), QStringLiteral("Child"))};
    const QList<RawApp> apps = {app(QStringLiteral("Nowhere/"), QStringLiteral("lost.desktop"))};
    const Node root = build(folders, apps);

    QCOMPARE(root.folders.size(), size_t(1));
    QCOMPARE(root.folders.front().relPath, QStringLiteral("Ghost/Child/"));
    QCOMPARE(root.apps.size(), size_t(1));
    QCOMPARE(root.apps.front().storageId, QStringLiteral("lost.desktop"));
}

void TestMenuTree::previewMembers_gathers_subtree_capped()
{
    const Node root = sampleTree();
    const Node *edu = findNode(root, QStringLiteral("Education/"));
    QVERIFY(edu);

    // Own app first, then the descendant's apps, capped at the limit.
    const QStringList three = previewMembers(*edu, 3);
    QCOMPARE(three, QStringList({QStringLiteral("edu.desktop"), QStringLiteral("sci1.desktop"), QStringLiteral("sci2.desktop")}));

    const QStringList one = previewMembers(*edu, 1);
    QCOMPARE(one, QStringList({QStringLiteral("edu.desktop")}));

    QVERIFY(previewMembers(*edu, 0).isEmpty());
}

void TestMenuTree::model_lists_current_level()
{
    MenuTreeModel model;
    // The model contract, checked on every change.
    QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
    model.setTree(sampleTree());

    // Root: one folder row (Education) + one app row (rootapp), folder first.
    QCOMPARE(model.rowCount(), 2);
    QCOMPARE(model.data(model.index(0), AbstractGroupedModel::EntryTypeRole).toInt(), int(AbstractGroupedModel::Folder));
    QCOMPARE(model.data(model.index(0), AbstractGroupedModel::FolderIdRole).toString(), QStringLiteral("Education/"));
    QCOMPARE(model.data(model.index(0), Qt::DisplayRole).toString(), QStringLiteral("Education"));
    QCOMPARE(model.data(model.index(1), AbstractGroupedModel::EntryTypeRole).toInt(), int(AbstractGroupedModel::App));
    QCOMPARE(model.data(model.index(1), AbstractGroupedModel::FavoriteIdRole).toString(), QStringLiteral("applications:rootapp.desktop"));

    QVERIFY(!model.canGoBack());
    QCOMPARE(model.currentPath(), QString());
    QCOMPARE(model.currentFolderName(), QString());
}

void TestMenuTree::model_navigates_in_and_out()
{
    MenuTreeModel model;
    // The model contract, checked on every change.
    QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
    model.setTree(sampleTree());
    QSignalSpy pathSpy(&model, &MenuTreeModel::pathChanged);

    model.enterFolder(QStringLiteral("Education/"));
    QCOMPARE(pathSpy.count(), 1);
    QCOMPARE(model.currentPath(), QStringLiteral("Education/"));
    QCOMPARE(model.currentFolderName(), QStringLiteral("Education"));
    QVERIFY(model.canGoBack());
    // Education level: Science folder + edu app.
    QCOMPARE(model.rowCount(), 2);
    QCOMPARE(model.data(model.index(0), AbstractGroupedModel::FolderIdRole).toString(), QStringLiteral("Education/Science/"));

    model.enterFolder(QStringLiteral("Education/Science/"));
    QCOMPARE(model.currentPath(), QStringLiteral("Education/Science/"));
    // Two leaf apps, no sub-folders.
    QCOMPARE(model.rowCount(), 2);
    QCOMPARE(model.data(model.index(0), AbstractGroupedModel::EntryTypeRole).toInt(), int(AbstractGroupedModel::App));

    model.goBack();
    QCOMPARE(model.currentPath(), QStringLiteral("Education/"));
    model.goBack();
    QCOMPARE(model.currentPath(), QString());
    QVERIFY(!model.canGoBack());
    // goBack at the root is a no-op (no extra signal).
    const int before = pathSpy.count();
    model.goBack();
    QCOMPARE(pathSpy.count(), before);
}

// The folder header's crumbs: the levels between the floor and the open
// group, highest first, and a jump to any of them - up the trail only.
void TestMenuTree::model_trail_goes_to_any_level()
{
    const QList<RawFolder> folders = {
        folder(QStringLiteral("Games/"), QStringLiteral("Games")),
        folder(QStringLiteral("Games/Arcade/"), QStringLiteral("Arcade")),
        folder(QStringLiteral("Games/Arcade/Pinball/"), QStringLiteral("Pinball")),
        folder(QStringLiteral("Games/Arcade/Pinball/Tables/"), QStringLiteral("Tables")),
        folder(QStringLiteral("Games/Board/"), QStringLiteral("Board")),
    };
    const QList<RawApp> apps = {
        app(QStringLiteral("Games/Arcade/Pinball/Tables/"), QStringLiteral("table.desktop")),
        app(QStringLiteral("Games/Board/"), QStringLiteral("chess.desktop")),
    };
    MenuTreeModel model;
    QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
    model.setTree(build(folders, apps));
    const auto paths = [&model] {
        QStringList out;
        for (const QVariant &level : model.trail()) {
            out << level.toMap().value(QStringLiteral("path")).toString() + QLatin1Char('=') + level.toMap().value(QStringLiteral("name")).toString();
        }
        return out;
    };
    const auto open = [&model](const QString &path) {
        while (model.canGoBack()) {
            model.goBack();
        }
        for (const QString &level : {QStringLiteral("Games/"), QStringLiteral("Games/Arcade/"), QStringLiteral("Games/Arcade/Pinball/"), path}) {
            if (path.startsWith(level) && level.size() > model.currentPath().size()) {
                model.enterFolder(level);
            }
        }
    };
    QVERIFY(model.trail().isEmpty());
    model.enterFolder(QStringLiteral("Games/"));
    QVERIFY2(model.trail().isEmpty(), "right under the floor: Back's level only");
    open(QStringLiteral("Games/Arcade/Pinball/Tables/"));
    QCOMPARE(paths(), (QStringList{QStringLiteral("Games/=Games"), QStringLiteral("Games/Arcade/=Arcade"), QStringLiteral("Games/Arcade/Pinball/=Pinball")}));

    QSignalSpy pathSpy(&model, &MenuTreeModel::pathChanged);
    // Not on the trail: the floor, the open group, a sibling, one below.
    model.goTo(QString());
    model.goTo(QStringLiteral("Games/Arcade/Pinball/Tables/"));
    model.goTo(QStringLiteral("Games/Board/"));
    model.goTo(QStringLiteral("Games/Arcade/Pinball/Tables/Nothing/"));
    QCOMPARE(pathSpy.count(), 0);
    // Two levels up at once, a missing trailing slash tolerated.
    model.goTo(QStringLiteral("Games/Arcade"));
    QCOMPARE(model.currentPath(), QStringLiteral("Games/Arcade/"));
    QCOMPARE(paths(), (QStringList{QStringLiteral("Games/=Games")}));
    QCOMPARE(pathSpy.count(), 1);

    // With a floor, the trail starts below it, and goes no higher.
    model.setRootPath(QStringLiteral("Games"));
    open(QStringLiteral("Games/Arcade/Pinball/Tables/"));
    QCOMPARE(paths(), (QStringList{QStringLiteral("Games/Arcade/=Arcade"), QStringLiteral("Games/Arcade/Pinball/=Pinball")}));
    model.goTo(QStringLiteral("Games/"));
    QCOMPARE(model.currentPath(), QStringLiteral("Games/Arcade/Pinball/Tables/"));
    model.goTo(QStringLiteral("Games/Arcade/"));
    QCOMPARE(model.currentPath(), QStringLiteral("Games/Arcade/"));
}

void TestMenuTree::model_ignores_unknown_folder()
{
    MenuTreeModel model;
    // The model contract, checked on every change.
    QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
    model.setTree(sampleTree());
    QSignalSpy pathSpy(&model, &MenuTreeModel::pathChanged);

    model.enterFolder(QStringLiteral("Does/Not/Exist/"));
    QCOMPARE(pathSpy.count(), 0);
    QCOMPARE(model.currentPath(), QString());
    QCOMPARE(model.rowCount(), 2);
}

void TestMenuTree::model_rootPath_floors_navigation()
{
    MenuTreeModel model;
    // The model contract, checked on every change.
    QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
    model.setTree(sampleTree());

    // Floor at Education: it becomes the root, so no Back there.
    model.setRootPath(QStringLiteral("Education")); // missing slash tolerated
    QCOMPARE(model.currentPath(), QStringLiteral("Education/"));
    QVERIFY(!model.canGoBack());
    QCOMPARE(model.currentFolderName(), QStringLiteral("Education"));

    // Drill into the sub-folder → Back appears.
    model.enterFolder(QStringLiteral("Education/Science/"));
    QVERIFY(model.canGoBack());
    model.goBack();
    QCOMPARE(model.currentPath(), QStringLiteral("Education/"));
    QVERIFY(!model.canGoBack());
    // Back at the floor is a no-op — it never climbs to all-categories.
    model.goBack();
    QCOMPARE(model.currentPath(), QStringLiteral("Education/"));

    // A folder outside the floor is not entered.
    model.setRootPath(QStringLiteral("Education/Science/"));
    model.enterFolder(QStringLiteral("Education/"));
    QCOMPARE(model.currentPath(), QStringLiteral("Education/Science/"));
    QVERIFY(!model.canGoBack());
    model.setRootPath(QStringLiteral("Education/"));

    // Re-floor at all categories.
    model.setRootPath(QString());
    QCOMPARE(model.currentPath(), QString());
}

void TestMenuTree::model_enterFolder_tolerates_missing_slash()
{
    MenuTreeModel model;
    // The model contract, checked on every change.
    QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
    model.setTree(sampleTree());
    // The category bar hands a menu path without the trailing slash KServiceGroup
    // uses; it must still enter the right folder.
    model.enterFolder(QStringLiteral("Education"));
    QCOMPARE(model.currentPath(), QStringLiteral("Education/"));
}

void TestMenuTree::model_folderAppIds_lists_direct_apps()
{
    MenuTreeModel model;
    // The model contract, checked on every change.
    QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
    model.setTree(sampleTree());
    // Direct apps only: Education's subfolder apps are not part of it.
    QCOMPARE(model.folderAppIds(QStringLiteral("Education/")), QStringList{QStringLiteral("edu.desktop")});
    QCOMPARE(model.folderAppIds(QStringLiteral("Education/Science")), (QStringList{QStringLiteral("sci1.desktop"), QStringLiteral("sci2.desktop")}));
    QVERIFY(model.folderAppIds(QStringLiteral("Missing/")).isEmpty());
    QVERIFY(model.folderAppIds(QString()).isEmpty());
}

void TestMenuTree::model_hideEmpty_drops_empty_folders()
{
    // Two top-level folders: one with an app, one empty (and one empty subfolder).
    const QList<RawFolder> folders = {
        folder(QStringLiteral("Full/"), QStringLiteral("Full")),
        folder(QStringLiteral("Empty/"), QStringLiteral("Empty")),
        folder(QStringLiteral("Empty/Deep/"), QStringLiteral("Deep")),
    };
    const QList<RawApp> apps = {app(QStringLiteral("Full/"), QStringLiteral("a.desktop"))};

    MenuTreeModel model;
    // The model contract, checked on every change.
    QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
    model.setTree(build(folders, apps));
    QCOMPARE(model.rowCount(), 2); // both folders shown by default

    model.setHideEmpty(true);
    // The empty folder (no app anywhere in its subtree) is gone; Full stays.
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(model.data(model.index(0), AbstractGroupedModel::FolderIdRole).toString(), QStringLiteral("Full/"));

    model.setHideEmpty(false);
    QCOMPARE(model.rowCount(), 2);
}

// An app the user hid is not in the menu folders - no row, no preview icon,
// not launched with its folder - and a folder of hidden apps only is empty.
// Unhidden, all of it is back.
void TestMenuTree::model_hidden_apps_leave_rows_previews_and_launches()
{
    MenuTreeModel model;
    QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
    model.setTree(sampleTree());
    model.setHideEmpty(true);
    model.setHiddenApps({QStringLiteral("rootapp.desktop"), QStringLiteral("edu.desktop"), QStringLiteral("sci1.desktop")});

    // The root: the Education folder only; its preview without the hidden.
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(model.folderMembers(model.folderIdAt(0)), QStringList{QStringLiteral("sci2.desktop")});
    model.enterFolder(QStringLiteral("Education/Science/"));
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(model.data(model.index(0), AbstractGroupedModel::FavoriteIdRole).toString(), QStringLiteral("applications:sci2.desktop"));
    QCOMPARE(model.folderAppIds(QStringLiteral("Education/Science/")), QStringList{QStringLiteral("sci2.desktop")});

    // The last one hidden: Science is empty, and so is Education above it.
    model.setHiddenApps({QStringLiteral("rootapp.desktop"), QStringLiteral("edu.desktop"), QStringLiteral("sci1.desktop"), QStringLiteral("sci2.desktop")});
    QCOMPARE(model.rowCount(), 0);
    model.goBack();
    model.goBack();
    QCOMPARE(model.rowCount(), 0);

    model.setHiddenApps({});
    QCOMPARE(model.rowCount(), 2); // Education and rootapp
}

void TestMenuTree::model_is_not_editable()
{
    MenuTreeModel model;
    // The model contract, checked on every change.
    QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
    QVERIFY(!model.isEditable());
}

// Any KSycoca change (an install, a menu edit) rebuilds the tree. The folder
// the user is in, and the category floor, stay when they still exist.
void TestMenuTree::model_rebuild_keeps_the_open_folder()
{
    MenuTreeModel model;
    // The model contract, checked on every change.
    QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
    model.setTree(sampleTree());
    model.setRootPath(QStringLiteral("Education/"));
    model.enterFolder(QStringLiteral("Education/Science/"));

    model.setTree(sampleTree()); // the same menu, rebuilt
    QCOMPARE(model.currentPath(), QStringLiteral("Education/Science/"));
    model.goBack();
    QCOMPARE(model.currentPath(), QStringLiteral("Education/")); // the floor held

    // A folder that is gone: back to the root.
    model.enterFolder(QStringLiteral("Education/Science/"));
    model.setTree(Node{});
    QCOMPARE(model.currentPath(), QString());
}

// A category tab with no folder of its own (the menu-root apps' "Other")
// shows those apps, not the whole menu.
void TestMenuTree::model_showRootApps_lists_only_the_root_apps()
{
    MenuTreeModel model;
    model.setTree(sampleTree());
    QCOMPARE(model.rowCount(), 2); // Education + rootapp
    model.showRootApps();
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(model.data(model.index(0, 0), MenuTreeModel::FavoriteIdRole).toString(), QStringLiteral("applications:rootapp.desktop"));
    model.setRootPath(QString()); // All again: the folders are back
    QCOMPARE(model.rowCount(), 2);
}

// The menu-root apps joined to a top-level folder's category (its caption
// is the root's label, MenuScanner::shareRootCategory): rooted at that
// folder, the tab shows them too, as the other two views do under the same
// tab. Not one level down.
void TestMenuTree::model_aFolderTheRootAppsJoinShowsThem()
{
    MenuTreeModel model;
    model.setTree(sampleTree());
    model.setRootPath(QStringLiteral("Education/"));
    const int alone = model.rowCount();
    model.setRootPath(QStringLiteral("Education/"), true);
    QCOMPARE(model.rowCount(), alone + 1);
    QCOMPARE(model.data(model.index(alone, 0), MenuTreeModel::FavoriteIdRole).toString(), QStringLiteral("applications:rootapp.desktop"));
    model.setRootPath(QStringLiteral("Education/"));
    QCOMPARE(model.rowCount(), alone);
}

// A folder's .directory file name reaches its node: a rename writes a copy
// of it (docs/menu-editing.md).
void TestMenuTree::build_keeps_the_directory_files()
{
    RawFolder named = folder(QStringLiteral("Utilities/"), QStringLiteral("Utilities"));
    named.directoryFile = QStringLiteral("kf6-utilities.directory");
    const Node root = build({named, folder(QStringLiteral("Graphics/"), QStringLiteral("Graphics"))}, {});
    QCOMPARE(findNode(root, QStringLiteral("Utilities/"))->directoryFile, QStringLiteral("kf6-utilities.directory"));
    QVERIFY(findNode(root, QStringLiteral("Graphics/"))->directoryFile.isEmpty());
}

// An edit shown at once: an app out of one folder and into another, once;
// where an app is, in the tree's order.
void TestMenuTree::edits_move_an_app_in_the_tree()
{
    Node root = sampleTree();
    QCOMPARE(placesOf(root, QStringLiteral("edu.desktop")), QStringList{QStringLiteral("Education/")});
    QVERIFY(removeApp(root, QStringLiteral("edu.desktop"), QStringLiteral("Education/")));
    QVERIFY(!removeApp(root, QStringLiteral("edu.desktop"), QStringLiteral("Education/")));
    QVERIFY(addApp(root, AppLeaf{QStringLiteral("edu.desktop"), QStringLiteral("Edu")}, QStringLiteral("Education/Science/")));
    QVERIFY(addApp(root, AppLeaf{QStringLiteral("edu.desktop"), QStringLiteral("Edu")}, QStringLiteral("Education/Science/")));
    QCOMPARE(findNode(root, QStringLiteral("Education/Science/"))->apps.size(), 3u);
    QCOMPARE(findNode(root, QStringLiteral("Education/Science/"))->apps.back().name, QStringLiteral("Edu"));
    QVERIFY(addApp(root, AppLeaf{QStringLiteral("edu.desktop"), QStringLiteral("Edu")}, QString()));
    QCOMPARE(placesOf(root, QStringLiteral("edu.desktop")), (QStringList{QString(), QStringLiteral("Education/Science/")}));
    QVERIFY(!addApp(root, AppLeaf{QStringLiteral("x.desktop"), QStringLiteral("X")}, QStringLiteral("Nowhere/")));
}

// A folder taken out with all in it, and put elsewhere under a path of
// its own - its folders' paths following.
void TestMenuTree::edits_move_a_folder_in_the_tree()
{
    Node root = sampleTree();
    QVERIFY(!takeFolder(root, QString()));
    QVERIFY(!takeFolder(root, QStringLiteral("Nowhere/")));
    std::optional<Node> education = takeFolder(root, QStringLiteral("Education/"));
    QVERIFY(education);
    QVERIFY(!findNode(root, QStringLiteral("Education/")));
    QVERIFY(!findNode(root, QStringLiteral("Education/Science/")));
    root.folders.push_back(Node{QStringLiteral("Work/"), QStringLiteral("Work"), QString(), QString(), {}, {}});
    education->relPath = QStringLiteral("Work/Learning/");
    QVERIFY(addFolder(root, std::move(*education), QStringLiteral("Work/")));
    const Node *science = findNode(root, QStringLiteral("Work/Learning/Science/"));
    QVERIFY(science);
    QCOMPARE(science->apps.size(), 2u);
    QCOMPARE(findNode(root, QStringLiteral("Work/Learning/"))->name, QStringLiteral("Education"));
    QVERIFY(!addFolder(root, Node{QStringLiteral("X/"), {}, {}, {}, {}, {}}, QStringLiteral("Nowhere/")));
}

QTEST_MAIN(TestMenuTree)
#include "test_menutree.moc"
