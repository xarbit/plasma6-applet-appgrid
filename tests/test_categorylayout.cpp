/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    CategoryLayout: the sorted apps grouped into a section per category, and
    within each by subfolder - flat, under sub-headers, or as folder tiles.
*/

#include "categorylayout.h"

#include <QTest>

using CategoryLayout::App;
using CategoryLayout::Group;
using CategoryLayout::Item;
using CategoryLayout::Section;
using CategoryLayout::Subfolders;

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

App placed(const QStringList &folders)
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
    return app;
}

// In the sort's order: 0 GCompris (Education), 1 Parley (Languages),
// 2 KBruch (Mathematics), 3 Kig (Algebra), 4 KTouch (Education and Games).
// Languages is met first, the menu lists Mathematics first.
QList<App> sample()
{
    return {
        placed({QStringLiteral("Education/")}),
        placed({QStringLiteral("Education/Languages/")}),
        placed({QStringLiteral("Education/Mathematics/")}),
        placed({QStringLiteral("Education/Mathematics/Algebra/")}),
        placed({QStringLiteral("Education/"), QStringLiteral("Games/")}),
    };
}

Item app(int index)
{
    return Item{index, {}, {}};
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

    // Flat: a section per category, its apps once each in the sort's order.
    void flatKeepsTheSortsOrder()
    {
        const QList<Section> sections = CategoryLayout::sections(sample(), kOrder, kFolders, Subfolders::Flat);
        const QList<Section> expected{
            {QStringLiteral("Education"), {Group{QString(), {app(0), app(1), app(2), app(3), app(4)}}}},
            {QStringLiteral("Games"), {Group{QString(), {app(4)}}}},
        };
        QCOMPARE(sections, expected);
    }

    // With titles: the category's own apps first, then a group per
    // first-level subfolder in the menu's order; a deeper folder folds into
    // its first-level one.
    void titledGroupsBySubfolderInTheMenusOrder()
    {
        const QList<Section> sections = CategoryLayout::sections(sample(), kOrder, kFolders, Subfolders::Titled);
        QCOMPARE(sections.size(), 2);
        const QList<Group> expected{
            Group{QString(), {app(0), app(4)}},
            Group{QStringLiteral("Education/Mathematics/"), {app(2), app(3)}},
            Group{QStringLiteral("Education/Languages/"), {app(1)}},
        };
        QCOMPARE(sections.at(0).groups, expected);
        QCOMPARE(sections.at(1).groups, (QList<Group>{Group{QString(), {app(4)}}}));
    }

    // As folders: the category's own apps, then a tile per subfolder that
    // holds a shown app, with its members in the sort's order.
    void foldersMakeTilesWithTheirMembers()
    {
        const QList<Section> sections = CategoryLayout::sections(sample(), kOrder, kFolders, Subfolders::Folders);
        const QList<Item> expected{
            app(0),
            app(4),
            Item{-1, QStringLiteral("Education/Mathematics/"), {2, 3}},
            Item{-1, QStringLiteral("Education/Languages/"), {1}},
        };
        QCOMPARE(sections.at(0).groups, (QList<Group>{Group{QString(), expected}}));
    }

    // A subfolder with no shown app has no header and no tile; a category
    // with none has no section.
    void emptyGroupsAndSectionsAreLeftOut()
    {
        const QList<App> apps{placed({QStringLiteral("Education/Languages/")})};
        const QList<Section> titled = CategoryLayout::sections(apps, kOrder, kFolders, Subfolders::Titled);
        QCOMPARE(titled.size(), 1);
        QCOMPARE(titled.at(0).groups, (QList<Group>{Group{QStringLiteral("Education/Languages/"), {app(0)}}}));
        QVERIFY(CategoryLayout::sections({}, kOrder, kFolders, Subfolders::Folders).isEmpty());
    }

    // An app the menu places in no folder of a category it belongs to (the
    // root apps joined to a folder, A12-DS; a source without folders) is
    // among the category's own apps.
    void anAppWithoutAFolderIsTheCategorysOwn()
    {
        App rootApp;
        rootApp.categories = {QStringLiteral("Education")};
        rootApp.folders = {QString()};
        const QList<Section> sections = CategoryLayout::sections({rootApp}, kOrder, kFolders, Subfolders::Titled);
        QCOMPARE(sections.at(0).groups, (QList<Group>{Group{QString(), {app(0)}}}));
    }

    // The sections are the order's categories, in its order (the model's
    // list, or one category for its tab); an empty order takes every
    // category as first met (a source with no list).
    void sectionsFollowTheOrder()
    {
        const QStringList gamesFirst{QStringLiteral("Games"), QStringLiteral("Education")};
        const QList<Section> sections = CategoryLayout::sections(sample(), gamesFirst, kFolders, Subfolders::Flat);
        QCOMPARE(sections.at(0).category, QStringLiteral("Games"));
        const QList<Section> unordered = CategoryLayout::sections(sample(), {}, kFolders, Subfolders::Flat);
        QCOMPARE(unordered.size(), 2);
        QCOMPARE(unordered.at(0).category, QStringLiteral("Education"));
        const QList<Section> one = CategoryLayout::sections(sample(), {QStringLiteral("Games")}, kFolders, Subfolders::Flat);
        QCOMPARE(one.size(), 1);
        QCOMPARE(one.at(0).category, QStringLiteral("Games"));
    }
};

QTEST_GUILESS_MAIN(TestCategoryLayout)
#include "test_categorylayout.moc"
