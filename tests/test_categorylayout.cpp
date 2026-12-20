/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    CategoryLayout: the apps grouped into a section per category - its own
    apps, then a group per subfolder - each in the menu editor's order.
*/

#include "menu/categorylayout.h"

#include <QTest>

using CategoryLayout::App;
using CategoryLayout::Group;
using CategoryLayout::Section;

namespace
{
// The menu: Education holds Mathematics, then Languages (not the alphabet's
// order), Mathematics a deeper Algebra; Games has no subfolder.
const QList<MenuTree::RawFolder> kFolders{
    {QStringLiteral("Education/"), QStringLiteral("Bildung"), QString()},
    {QStringLiteral("Education/Mathematics/"), QStringLiteral("Mathematik"), QString()},
    {QStringLiteral("Education/Mathematics/Algebra/"), QStringLiteral("Algebra"), QString()},
    {QStringLiteral("Education/Languages/"), QStringLiteral("Sprachen"), QString()},
    {QStringLiteral("Games/"), QStringLiteral("Spiele"), QString()},
};

// @p menuPositions: where the menu lists the app in each folder; one value
// stands for all of them.
App placed(const QStringList &folders, const QList<int> &menuPositions)
{
    App app;
    for (const QString &folder : folders) {
        const QString key = folder.section(QLatin1Char('/'), 0, 0);
        const QString category = key.isEmpty() ? QStringLiteral("Other") : key;
        if (!app.categories.contains(category)) {
            app.categories.append(category);
        }
    }
    app.folders = folders;
    for (qsizetype i = 0; i < folders.size(); ++i) {
        app.menuPositions.append(menuPositions.value(i, menuPositions.value(0, -1)));
    }
    return app;
}

// The apps as the model holds them (by name), each with its place in the
// menu: 0 GCompris (Education, 4th), 1 Kig (Algebra, 3rd), 2 KTouch
// (Education and Games, 1st), 3 Parley (Languages, 0th), 4 KBruch
// (Mathematics, 2nd). Languages is met first, the menu lists Mathematics
// first.
QList<App> sample()
{
    return {
        placed({QStringLiteral("Education/")}, {4}),
        placed({QStringLiteral("Education/Mathematics/Algebra/")}, {3}),
        placed({QStringLiteral("Education/"), QStringLiteral("Games/")}, {1}),
        placed({QStringLiteral("Education/Languages/")}, {0}),
        placed({QStringLiteral("Education/Mathematics/")}, {2}),
    };
}

const QStringList kOrder{QStringLiteral("Education"), QStringLiteral("Games")};
}

class TestCategoryLayout : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void subfolderIsTheFirstLevelBelowTheCategory()
    {
        QCOMPARE(CategoryLayout::subfolderOf(QStringLiteral("Education/Mathematics/Algebra/"), QStringLiteral("Education")),
                 QStringLiteral("Education/Mathematics/"));
        QCOMPARE(CategoryLayout::subfolderOf(QStringLiteral("Education/"), QStringLiteral("Education")), QString());
        QCOMPARE(CategoryLayout::subfolderOf(QStringLiteral("Games/"), QStringLiteral("Education")), QString());
    }

    // The category's own apps first, then a group per first-level subfolder
    // in the menu's order (a deeper folder folds into its first-level one);
    // within each group the menu editor's order (#223), not the model's.
    void groupsBySubfolderInTheMenusOrder()
    {
        const QList<Section> sections = CategoryLayout::sections(sample(), kOrder, kFolders);
        QCOMPARE(sections.size(), 2);
        const QList<Group> education{
            Group{QString(), {2, 0}},
            Group{QStringLiteral("Education/Mathematics/"), {4, 1}},
            Group{QStringLiteral("Education/Languages/"), {3}},
        };
        QCOMPARE(sections.at(0).groups, education);
        QCOMPARE(sections.at(1).groups, (QList<Group>{Group{QString(), {2}}}));
    }

    // An app the menu does not place comes after the placed ones, in the
    // order it came.
    // An app the menu lists in two folders takes its place in each: KTouch
    // first in Education, between Zeta and Alpha in Games. One position, its
    // first, put it first in Games too (review 2026-12-15, A1-SO).
    void anAppInTwoFoldersTakesItsPlaceInEach()
    {
        const QList<App> apps{
            placed({QStringLiteral("Games/")}, {8}), // 0 Alpha
            placed({QStringLiteral("Education/"), QStringLiteral("Games/")}, {1, 7}), // 1 KTouch
            placed({QStringLiteral("Education/")}, {2}), // 2 Kig
            placed({QStringLiteral("Games/")}, {5}), // 3 Zeta
        };
        const QList<Section> out = sections(apps, kOrder, kFolders);
        QCOMPARE(out.size(), 2);
        QCOMPARE(out.at(0).groups.at(0).apps, (QList<int>{1, 2}));
        QCOMPARE(out.at(1).groups.at(0).apps, (QList<int>{3, 1, 0}));
    }

    void anUnplacedAppComesLast()
    {
        const QList<App> apps{placed({QStringLiteral("Games/")}, {-1}), placed({QStringLiteral("Games/")}, {5})};
        const QList<Section> sections = CategoryLayout::sections(apps, {QStringLiteral("Games")}, kFolders);
        QCOMPARE(sections.at(0).groups, (QList<Group>{Group{QString(), {1, 0}}}));
    }

    // A subfolder with no app has no group; a category with none, no
    // section.
    void emptyGroupsAndSectionsAreLeftOut()
    {
        const QList<App> apps{placed({QStringLiteral("Education/Languages/")}, {0})};
        const QList<Section> sections = CategoryLayout::sections(apps, kOrder, kFolders);
        QCOMPARE(sections.size(), 1);
        QCOMPARE(sections.at(0).groups, (QList<Group>{Group{QStringLiteral("Education/Languages/"), {0}}}));
        QVERIFY(CategoryLayout::sections({}, kOrder, kFolders).isEmpty());
    }

    // An app the menu places in no folder of a category it belongs to (the
    // root apps joined to a folder, A12-DS; a source without folders) is
    // among the category's own apps.
    void anAppWithoutAFolderIsTheCategorysOwn()
    {
        App rootApp;
        rootApp.categories = {QStringLiteral("Education")};
        rootApp.folders = {QString()};
        const QList<Section> sections = CategoryLayout::sections({rootApp}, kOrder, kFolders);
        QCOMPARE(sections.at(0).groups, (QList<Group>{Group{QString(), {0}}}));
    }

    // The sections are the order's categories, in its order (the model's
    // list); an empty order takes every category as first met (a source
    // with no list).
    void sectionsFollowTheOrder()
    {
        const QStringList gamesFirst{QStringLiteral("Games"), QStringLiteral("Education")};
        QCOMPARE(CategoryLayout::sections(sample(), gamesFirst, kFolders).at(0).category, QStringLiteral("Games"));
        const QList<Section> unordered = CategoryLayout::sections(sample(), {}, kFolders);
        QCOMPARE(unordered.size(), 2);
        QCOMPARE(unordered.at(0).category, QStringLiteral("Education"));
        QCOMPARE(CategoryLayout::sections(sample(), {QStringLiteral("Games")}, kFolders).size(), 1);
    }
};

QTEST_GUILESS_MAIN(TestCategoryLayout)
#include "test_categorylayout.moc"
