/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    AppModel's pure helper: categoryInfo(), what each category is besides its
    shown name - testable without KService / KSycoca.
*/

#include <QTest>

#include "appmodel.h"
#include "menuscanner.h"

class TestAppModelHelpers : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void categoryKeysAreStable();
    void theRootAppsCategoryIsTheirs();
};

// A category is keyed by its top-level menu folder, which does not follow the
// language (review 2026-12-13, Z1-DS); its caption is only the shown name.
void TestAppModelHelpers::categoryKeysAreStable()
{
    const QList<MenuTree::RawFolder> folders{{QStringLiteral("Games/"), QStringLiteral("Spiele"), QStringLiteral("games-icon")},
                                             {QStringLiteral("Games/Arcade/"), QStringLiteral("Arcade"), QString()}};
    const QHash<QString, AppModel::CategoryInfo> info = AppModel::categoryInfo(folders);
    // One record per top-level folder: name, icon and menu folder together
    // (review 2026-12-14 second round, R3-A).
    QCOMPARE(info.value(QStringLiteral("Games")).name, QStringLiteral("Spiele"));
    QCOMPARE(info.value(QStringLiteral("Games")).icon, QStringLiteral("games-icon"));
    QCOMPARE(info.value(QStringLiteral("Games")).menuPath, QStringLiteral("Games"));
    QVERIFY(!info.contains(QStringLiteral("Games/Arcade"))); // not top level
    QVERIFY(!info.contains(QStringLiteral("Arcade")));
    // The menu-root apps' category: keyed "Other", named translated, no
    // menu folder to edit (A10-DS).
    QCOMPARE(info.value(QStringLiteral("Other")).name, MenuScanner::rootCategoryLabel());
    QVERIFY(info.value(QStringLiteral("Other")).menuPath.isEmpty());
    // A real folder keyed "Other" is that category.
    const QList<MenuTree::RawFolder> otherFolder{{QStringLiteral("Other/"), QStringLiteral("Sonstiges"), QString()}};
    QCOMPARE(AppModel::categoryInfo(otherFolder).value(QStringLiteral("Other")).menuPath, QStringLiteral("Other"));
}

// The category the menu-root apps carry: "Other", or a top-level folder's
// they joined (MenuScanner::shareRootCategory). Where that category has a
// folder, the folder view shows them in it too (review 2026-12-15, A2-SO).
void TestAppModelHelpers::theRootAppsCategoryIsTheirs()
{
    AppEntry rooted;
    rooted.storageId = QStringLiteral("root.desktop");
    rooted.folders = {QString()};
    rooted.categories = {QStringLiteral("Sonstiges")};
    AppEntry placed;
    placed.storageId = QStringLiteral("kate.desktop");
    placed.folders = {QStringLiteral("Development/")};
    placed.categories = {QStringLiteral("Development")};
    QCOMPARE(AppModel::rootAppsCategory({placed, rooted}), QStringLiteral("Sonstiges"));
    QVERIFY(AppModel::rootAppsCategory({placed}).isEmpty());
}

QTEST_MAIN(TestAppModelHelpers)
#include "test_appmodel_helpers.moc"
