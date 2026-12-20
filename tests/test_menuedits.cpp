/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    MenuEdits: each edit of docs/menu-editing.md's schema, alone and in
    sequence, on the user's menu file - what it writes, what it removes,
    and that the document it was given stays as it was.
*/

#include "menu/menuedits.h"

#include <QTest>

namespace
{
MenuDocument parsed(const QByteArray &content)
{
    auto document = MenuDocument::parse(content);
    if (!document) {
        qFatal("test document does not parse");
    }
    return *document;
}

// The <Filename>s of @p tag rules in every menu of @p path.
QStringList files(const MenuDocument &document, const QString &path, const QString &tag)
{
    QStringList out;
    for (const QDomElement &menu : document.menus(path)) {
        for (QDomElement rule = menu.firstChildElement(tag); !rule.isNull(); rule = rule.nextSiblingElement(tag)) {
            for (QDomElement file = rule.firstChildElement(QStringLiteral("Filename")); !file.isNull();
                 file = file.nextSiblingElement(QStringLiteral("Filename"))) {
                out << file.text();
            }
        }
    }
    return out;
}

int count(const MenuDocument &document, const QString &path, const QString &tag)
{
    int n = 0;
    for (const QDomElement &menu : document.menus(path)) {
        for (QDomElement child = menu.firstChildElement(tag); !child.isNull(); child = child.nextSiblingElement(tag)) {
            ++n;
        }
    }
    return n;
}

// A <Layout> as "kind:text" entries.
QStringList layout(const MenuDocument &document, const QString &path)
{
    QStringList out;
    const QDomElement element = document.menu(path).firstChildElement(QStringLiteral("Layout"));
    for (QDomElement entry = element.firstChildElement(); !entry.isNull(); entry = entry.nextSiblingElement()) {
        out << entry.tagName() + QLatin1Char(':') + (entry.tagName() == QLatin1String("Merge") ? entry.attribute(QStringLiteral("type")) : entry.text());
    }
    return out;
}

QStringList moves(const MenuDocument &document)
{
    QStringList out;
    for (const auto &move : document.moves()) {
        out << move.from + QStringLiteral(" > ") + move.to;
    }
    return out;
}

const QString kApp = QStringLiteral("org.kde.kate.desktop");
}

class TestMenuEdits : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void copyIncludesAndForgetsAnExclude()
    {
        const MenuDocument before = parsed("<Menu><Menu><Name>Office</Name><Exclude><Filename>org.kde.kate.desktop</Filename></Exclude></Menu></Menu>");
        const MenuDocument after = MenuEdits::copyApp(before, kApp, QStringLiteral("Office/"));
        QCOMPARE(files(after, QStringLiteral("Office/"), QStringLiteral("Include")), QStringList{kApp});
        QCOMPARE(count(after, QStringLiteral("Office/"), QStringLiteral("Exclude")), 0);
        // Twice is once.
        const MenuDocument again = MenuEdits::copyApp(after, kApp, QStringLiteral("Office"));
        QCOMPARE(files(again, QStringLiteral("Office/"), QStringLiteral("Include")), QStringList{kApp});
        // The given document is untouched.
        QCOMPARE(files(before, QStringLiteral("Office/"), QStringLiteral("Exclude")), QStringList{kApp});
    }

    // Out of a group: an <Exclude>, the <Include> of it gone in every menu
    // of that path, the rules' own <Filename>s and other apps left alone.
    void removeExcludesInEveryMenuOfThePath()
    {
        const MenuDocument before = parsed(
            "<Menu><Menu><Name>Utilities</Name><Include><Filename>org.kde.kate.desktop</Filename><Filename>other.desktop</Filename></Include></Menu>"
            "<Menu><Name>Utilities</Name><Include><Filename>org.kde.kate.desktop</Filename></Include>"
            "<Include><And><Filename>org.kde.kate.desktop</Filename></And></Include></Menu></Menu>");
        const MenuDocument after = MenuEdits::removeApp(before, kApp, QStringLiteral("Utilities/"));
        QCOMPARE(files(after, QStringLiteral("Utilities/"), QStringLiteral("Include")), QStringList{QStringLiteral("other.desktop")});
        QCOMPARE(files(after, QStringLiteral("Utilities/"), QStringLiteral("Exclude")), QStringList{kApp});
        // The emptied <Include> went; the rule with <And> stays as it was.
        QCOMPARE(count(after, QStringLiteral("Utilities/"), QStringLiteral("Include")), 2);
        QCOMPARE(after.menus(QStringLiteral("Utilities/")).at(1).firstChildElement(QStringLiteral("Include")).firstChildElement(QStringLiteral("And")).text(),
                 kApp);
    }

    void moveAndMoveBack()
    {
        const MenuDocument moved = MenuEdits::moveApp(MenuDocument(), kApp, QStringLiteral("Utilities/"), QStringLiteral("Office/"));
        QCOMPARE(files(moved, QStringLiteral("Utilities/"), QStringLiteral("Exclude")), QStringList{kApp});
        QCOMPARE(files(moved, QStringLiteral("Office/"), QStringLiteral("Include")), QStringList{kApp});
        const MenuDocument back = MenuEdits::moveApp(moved, kApp, QStringLiteral("Office/"), QStringLiteral("Utilities/"));
        QCOMPARE(files(back, QStringLiteral("Utilities/"), QStringLiteral("Include")), QStringList{kApp});
        QCOMPARE(count(back, QStringLiteral("Utilities/"), QStringLiteral("Exclude")), 0);
        QCOMPARE(files(back, QStringLiteral("Office/"), QStringLiteral("Exclude")), QStringList{kApp});
        QCOMPARE(count(back, QStringLiteral("Office/"), QStringLiteral("Include")), 0);
    }

    // A <Merge> of the groups before the first group, of the apps last: an
    // app the layout does not list comes after the listed ones. A kind the
    // order does not have is still merged; old layouts gone.
    void reorderWritesOneLayout()
    {
        const MenuDocument before = parsed(
            "<Menu><Menu><Name>Games</Name><Layout><Filename>old.desktop</Filename></Layout></Menu>"
            "<Menu><Name>Games</Name><Layout><Menuname>Old</Menuname></Layout></Menu></Menu>");
        const MenuDocument after =
            MenuEdits::reorder(before,
                               QStringLiteral("Games"),
                               {QStringLiteral("Arcade/"), QStringLiteral("b.desktop"), QStringLiteral("Board/"), QStringLiteral("a.desktop")});
        QCOMPARE(count(after, QStringLiteral("Games/"), QStringLiteral("Layout")), 1);
        QCOMPARE(layout(after, QStringLiteral("Games/")),
                 (QStringList{QStringLiteral("Merge:menus"),
                              QStringLiteral("Menuname:Arcade"),
                              QStringLiteral("Filename:b.desktop"),
                              QStringLiteral("Menuname:Board"),
                              QStringLiteral("Filename:a.desktop"),
                              QStringLiteral("Merge:files")}));
        const MenuDocument appsOnly = MenuEdits::reorder(MenuDocument(), QStringLiteral("Games/"), {QStringLiteral("b.desktop")});
        QCOMPARE(layout(appsOnly, QStringLiteral("Games/")),
                 (QStringList{QStringLiteral("Merge:menus"), QStringLiteral("Filename:b.desktop"), QStringLiteral("Merge:files")}));
        const MenuDocument groupsOnly = MenuEdits::reorder(MenuDocument(), QStringLiteral("Games/"), {QStringLiteral("Arcade/")});
        QCOMPARE(layout(groupsOnly, QStringLiteral("Games/")),
                 (QStringList{QStringLiteral("Merge:menus"), QStringLiteral("Menuname:Arcade"), QStringLiteral("Merge:files")}));
    }

    void sortingRemovesTheLayout()
    {
        const MenuDocument before = parsed(
            "<Menu><Menu><Name>Games</Name><Layout><Merge type=\"files\"/></Layout><Include><Filename>a.desktop</Filename></Include></Menu>"
            "<Menu><Name>Office</Name><Layout><Merge type=\"files\"/></Layout></Menu></Menu>");
        const MenuDocument after = MenuEdits::sortByName(before, QStringLiteral("Games/"));
        QCOMPARE(count(after, QStringLiteral("Games/"), QStringLiteral("Layout")), 0);
        QCOMPARE(files(after, QStringLiteral("Games/"), QStringLiteral("Include")), QStringList{QStringLiteral("a.desktop")});
        QCOMPARE(count(after, QStringLiteral("Office/"), QStringLiteral("Layout")), 1);
    }

    void aFreeName()
    {
        const MenuDocument document = parsed("<Menu><Menu><Name>Games</Name><Menu><Name>Old</Name><Deleted/></Menu></Menu></Menu>");
        QCOMPARE(MenuEdits::freeName(document, QStringLiteral("Games/"), QStringLiteral("Tools"), {}), QStringLiteral("Tools"));
        QCOMPARE(MenuEdits::freeName(document, QStringLiteral("Games/"), QStringLiteral("A/B"), {}), QStringLiteral("A-B"));
        QCOMPARE(MenuEdits::freeName(document, QStringLiteral("Games/"), QStringLiteral("Arcade"), {QStringLiteral("Arcade"), QStringLiteral("Arcade-2")}),
                 QStringLiteral("Arcade-3"));
        // A deleted menu of the name would swallow a new one.
        QCOMPARE(MenuEdits::freeName(document, QStringLiteral("Games/"), QStringLiteral("Old"), {}), QStringLiteral("Old-2"));
        QCOMPARE(MenuEdits::freeName(document, QStringLiteral("Games/"), QStringLiteral("  "), {}), QStringLiteral("Group"));
    }

    void aNewGroup()
    {
        const auto created =
            MenuEdits::createGroup(MenuDocument(), QStringLiteral("Games"), QStringLiteral("Retro/80s"), {}, QStringLiteral("Retro-80s.directory"));
        QCOMPARE(created.path, QStringLiteral("Games/Retro-80s/"));
        QCOMPARE(MenuDocument::childText(created.document.menu(created.path), QStringLiteral("Directory")), QStringLiteral("Retro-80s.directory"));
        const auto atTheRoot =
            MenuEdits::createGroup(MenuDocument(), QString(), QStringLiteral("Work"), {QStringLiteral("Work")}, QStringLiteral("Work.directory"));
        QCOMPARE(atTheRoot.path, QStringLiteral("Work-2/"));
    }

    // Moved once: a <Move> in the root, full paths without the slash,
    // <NotDeleted/> where it goes, out of the old parent's order.
    void aGroupMoves()
    {
        const MenuDocument before = parsed(
            "<Menu><Menu><Name>Games</Name><Include><Filename>a.desktop</Filename></Include></Menu>"
            "<Layout><Merge type=\"menus\"/><Menuname>Games</Menuname><Menuname>Office</Menuname></Layout></Menu>");
        const auto moved = MenuEdits::moveGroup(before, QStringLiteral("Games/"), QStringLiteral("Utilities/"), {});
        QVERIFY(moved);
        QCOMPARE(moved->path, QStringLiteral("Utilities/Games/"));
        QCOMPARE(moves(moved->document), QStringList{QStringLiteral("Games/ > Utilities/Games/")});
        QCOMPARE(MenuDocument::childText(moved->document.root().firstChildElement(QStringLiteral("Move")), QStringLiteral("New")),
                 QStringLiteral("Utilities/Games"));
        QCOMPARE(count(moved->document, QStringLiteral("Utilities/Games/"), QStringLiteral("Deleted")), 0);
        QCOMPARE(count(moved->document, QStringLiteral("Utilities/Games/"), QStringLiteral("NotDeleted")), 1);
        QCOMPARE(layout(moved->document, QString()), (QStringList{QStringLiteral("Merge:menus"), QStringLiteral("Menuname:Office")}));
        // What the file said about it stays at its own path: the move takes it.
        QCOMPARE(files(moved->document, QStringLiteral("Games/"), QStringLiteral("Include")), QStringList{QStringLiteral("a.desktop")});
    }

    void aGroupCannotMoveIntoItself()
    {
        QVERIFY(!MenuEdits::moveGroup(MenuDocument(), QStringLiteral("Games/"), QStringLiteral("Games/"), {}));
        QVERIFY(!MenuEdits::moveGroup(MenuDocument(), QStringLiteral("Games/"), QStringLiteral("Games/Arcade/"), {}));
        QVERIFY(!MenuEdits::moveGroup(MenuDocument(), QString(), QStringLiteral("Games/"), {}));
        // Into where it is already: nothing to do.
        QVERIFY(!MenuEdits::moveGroup(MenuDocument(), QStringLiteral("Games/Arcade/"), QStringLiteral("Games/"), {}));
        // A name that only starts like it is not inside it.
        QVERIFY(MenuEdits::moveGroup(MenuDocument(), QStringLiteral("Games/"), QStringLiteral("Games2/"), {}));
    }

    // A name shown there, or a menu of it the file has there (a deleted one
    // too: KDE would merge the two, its old rules with them).
    void aGroupMovedIntoATakenName()
    {
        const auto shown = MenuEdits::moveGroup(MenuDocument(), QStringLiteral("Games/"), QStringLiteral("Utilities/"), {QStringLiteral("Games")});
        QVERIFY(shown);
        QCOMPARE(shown->path, QStringLiteral("Utilities/Games-2/"));
        const auto deleted = MenuEdits::moveGroup(parsed("<Menu><Menu><Name>Utilities</Name><Menu><Name>Games</Name><Deleted/></Menu></Menu></Menu>"),
                                                  QStringLiteral("Games/"),
                                                  QStringLiteral("Utilities/"),
                                                  {});
        QVERIFY(deleted);
        QCOMPARE(deleted->path, QStringLiteral("Utilities/Games-2/"));
        QCOMPARE(count(deleted->document, QStringLiteral("Utilities/Games/"), QStringLiteral("Deleted")), 1);
    }

    // Moved again: one <Move>, rewritten; what was written at the place it
    // was shown goes along. Moved back: the <Move> goes, its name is its own.
    void aGroupMovedTwiceAndBack()
    {
        // What the file said about it before the first move stays at its
        // own path - which must not count as taken when it comes back.
        const MenuDocument start = MenuEdits::copyApp(MenuDocument(), QStringLiteral("added.desktop"), QStringLiteral("Games/"));
        auto once = MenuEdits::moveGroup(start, QStringLiteral("Games/"), QStringLiteral("Utilities/"), {});
        QVERIFY(once);
        const MenuDocument edited = MenuEdits::removeApp(once->document, QStringLiteral("chess.desktop"), once->path);
        const auto twice = MenuEdits::moveGroup(edited, once->path, QStringLiteral("Office/"), {});
        QVERIFY(twice);
        QCOMPARE(twice->path, QStringLiteral("Office/Games/"));
        QCOMPARE(moves(twice->document), QStringList{QStringLiteral("Games/ > Office/Games/")});
        QCOMPARE(files(twice->document, QStringLiteral("Office/Games/"), QStringLiteral("Exclude")), QStringList{QStringLiteral("chess.desktop")});
        QVERIFY(twice->document.menus(QStringLiteral("Utilities/Games/")).isEmpty());
        const auto back = MenuEdits::moveGroup(twice->document, twice->path, QString(), {});
        QVERIFY(back);
        QCOMPARE(back->path, QStringLiteral("Games/"));
        QVERIFY(moves(back->document).isEmpty());
        QCOMPARE(count(back->document, QStringLiteral("Games/"), QStringLiteral("NotDeleted")), 1);
        QCOMPARE(files(back->document, QStringLiteral("Games/"), QStringLiteral("Include")), QStringList{QStringLiteral("added.desktop")});
        QCOMPARE(files(back->document, QStringLiteral("Games/"), QStringLiteral("Exclude")), QStringList{QStringLiteral("chess.desktop")});
    }

    // Moved on into a taken name: what goes along takes the new name.
    // A group moved into a moved group goes along when that one moves on or
    // back: its <Move> follows (review 2026-12-20, K2 - it was left at the
    // old place, and KDE made a "Games" there again for it).
    void aGroupInsideAMovedGroupGoesAlong()
    {
        auto once = MenuEdits::moveGroup(MenuDocument(), QStringLiteral("Games/"), QStringLiteral("Utilities/"), {});
        QVERIFY(once);
        auto inside = MenuEdits::moveGroup(once->document, QStringLiteral("Office/"), once->path, {});
        QVERIFY(inside);
        QCOMPARE(inside->path, QStringLiteral("Utilities/Games/Office/"));
        // On to Graphics: Office with it.
        const auto on = MenuEdits::moveGroup(inside->document, once->path, QStringLiteral("Graphics/"), {});
        QVERIFY(on);
        QCOMPARE(moves(on->document), (QStringList{QStringLiteral("Games/ > Graphics/Games/"), QStringLiteral("Office/ > Graphics/Games/Office/")}));
        // Back to the top: Office inside it there.
        const auto back = MenuEdits::moveGroup(inside->document, once->path, QString(), {});
        QVERIFY(back);
        QCOMPARE(moves(back->document), QStringList{QStringLiteral("Office/ > Games/Office/")});
    }

    void aGroupMovedOnIntoATakenName()
    {
        auto once = MenuEdits::moveGroup(MenuDocument(), QStringLiteral("Games/"), QStringLiteral("Utilities/"), {});
        QVERIFY(once);
        const MenuDocument edited = MenuEdits::removeApp(once->document, QStringLiteral("chess.desktop"), once->path);
        const auto twice = MenuEdits::moveGroup(edited, once->path, QStringLiteral("Office/"), {QStringLiteral("Games")});
        QVERIFY(twice);
        QCOMPARE(twice->path, QStringLiteral("Office/Games-2/"));
        QCOMPARE(files(twice->document, QStringLiteral("Office/Games-2/"), QStringLiteral("Exclude")), QStringList{QStringLiteral("chess.desktop")});
        QVERIFY(twice->document.menus(QStringLiteral("Office/Games/")).isEmpty());
    }

    void aGroupGetsADirectoryFile()
    {
        const MenuDocument before = parsed(
            "<Menu><Menu><Name>Graphics</Name><Directory>old.directory</Directory></Menu>"
            "<Menu><Name>Graphics</Name><Directory>older.directory</Directory></Menu></Menu>");
        const MenuDocument after = MenuEdits::setDirectory(before, QStringLiteral("Graphics"), QStringLiteral("Graphics.directory"));
        QCOMPARE(count(after, QStringLiteral("Graphics/"), QStringLiteral("Directory")), 1);
        QCOMPARE(MenuDocument::childText(after.menu(QStringLiteral("Graphics/")), QStringLiteral("Directory")), QStringLiteral("Graphics.directory"));
    }

    void deleteOnce()
    {
        const MenuDocument before = parsed("<Menu><Menu><Name>Games</Name><NotDeleted/></Menu></Menu>");
        const MenuDocument after = MenuEdits::deleteGroup(MenuEdits::deleteGroup(before, QStringLiteral("Games/")), QStringLiteral("Games/"));
        QCOMPARE(count(after, QStringLiteral("Games/"), QStringLiteral("Deleted")), 1);
        QCOMPARE(count(after, QStringLiteral("Games/"), QStringLiteral("NotDeleted")), 0);
        QCOMPARE(MenuEdits::deleteGroup(before, QString()).serialize(), before.serialize());
    }

    // Undone: every menu of the path, the groups made in it, and where it
    // stood before a move; the moves and the other menus stay.
    void restoreOneGroup()
    {
        const MenuDocument before = parsed(
            "<Menu><Menu><Name>Games</Name><Exclude><Filename>a.desktop</Filename></Exclude><Menu><Name>Mine</Name></Menu></Menu>"
            "<Menu><Name>Office</Name><Include><Filename>a.desktop</Filename></Include></Menu>"
            "<Menu><Name>Games</Name><Layout><Merge type=\"files\"/></Layout></Menu>"
            "<Move><Old>Arcade</Old><New>Games/Arcade</New></Move>"
            "<Menu><Name>Arcade</Name><Include><Filename>b.desktop</Filename></Include></Menu></Menu>");
        const MenuDocument games = MenuEdits::restoreDefault(before, QStringLiteral("Games/"));
        QVERIFY(games.menus(QStringLiteral("Games/")).isEmpty());
        QCOMPARE(files(games, QStringLiteral("Office/"), QStringLiteral("Include")), QStringList{QStringLiteral("a.desktop")});
        QCOMPARE(moves(games), QStringList{QStringLiteral("Arcade/ > Games/Arcade/")});
        const MenuDocument arcade = MenuEdits::restoreDefault(before, QStringLiteral("Games/Arcade/"));
        QVERIFY(arcade.menus(QStringLiteral("Arcade/")).isEmpty());
        QCOMPARE(moves(arcade), QStringList{QStringLiteral("Arcade/ > Games/Arcade/")});
        QCOMPARE(MenuEdits::restoreDefault(before, QString()).serialize(), before.serialize());
    }

    // An app moved into it, or into a group made in it, goes back where it
    // came from; one moved out of it stays where it went (and is back in it).
    void restoringSendsTheAppsTakenInBack()
    {
        MenuDocument document = MenuEdits::moveApp(MenuDocument(), QStringLiteral("in.desktop"), QStringLiteral("Utilities/"), QStringLiteral("Games/"));
        document = MenuEdits::moveApp(document, QStringLiteral("deep.desktop"), QStringLiteral("Office/"), QStringLiteral("Games/Mine/"));
        document = MenuEdits::moveApp(document, QStringLiteral("out.desktop"), QStringLiteral("Games/"), QStringLiteral("Office/"));
        document = MenuEdits::removeApp(document, QStringLiteral("other.desktop"), QStringLiteral("Office/"));
        const MenuDocument restored = MenuEdits::restoreDefault(document, QStringLiteral("Games/"));
        QCOMPARE(count(restored, QStringLiteral("Utilities/"), QStringLiteral("Exclude")), 0);
        QCOMPARE(files(restored, QStringLiteral("Office/"), QStringLiteral("Exclude")), QStringList{QStringLiteral("other.desktop")});
        QCOMPARE(files(restored, QStringLiteral("Office/"), QStringLiteral("Include")), QStringList{QStringLiteral("out.desktop")});
    }
};

QTEST_GUILESS_MAIN(TestMenuEdits)

#include "test_menuedits.moc"
