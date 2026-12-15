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
};

// A category's key does not follow the language: its top-level menu folder
// (review 2026-12-13, Z1-DS).
void TestAppModelHelpers::categoryKeysAreStable()
{
    const QList<MenuTree::RawFolder> folders{{QStringLiteral("Games/"), QStringLiteral("Spiele"), QStringLiteral("games-icon")},
                                             {QStringLiteral("Games/Arcade/"), QStringLiteral("Arcade"), QString()}};
    const QHash<QString, AppModel::CategoryInfo> system = AppModel::categoryInfo(folders);
    // One record per top-level folder: key, icon and menu folder together
    // (review 2026-12-14 second round, R3-A).
    QCOMPARE(system.value(QStringLiteral("Spiele")).key, QStringLiteral("Games"));
    QCOMPARE(system.value(QStringLiteral("Spiele")).icon, QStringLiteral("games-icon"));
    QCOMPARE(system.value(QStringLiteral("Spiele")).menuPath, QStringLiteral("Games"));
    QVERIFY(!system.contains(QStringLiteral("Arcade"))); // not top level
    // The menu-root apps' category, translated, keyed "Other" (A10-DS).
    QCOMPARE(system.value(MenuScanner::rootCategoryLabel()).key, QStringLiteral("Other"));
    // A real folder with that caption keeps its own key (review 2026-12-14,
    // A12-DS).
    const QList<MenuTree::RawFolder> withOther{{QStringLiteral("Misc/"), MenuScanner::rootCategoryLabel(), QString()}};
    QCOMPARE(AppModel::categoryInfo(withOther).value(MenuScanner::rootCategoryLabel()).key, QStringLiteral("Misc"));
}

QTEST_MAIN(TestAppModelHelpers)
#include "test_appmodel_helpers.moc"
