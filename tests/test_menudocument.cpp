/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    MenuDocument: the user's menu file read and written back as it was - a
    file kmenuedit wrote byte for byte, what AppGrid does not edit (comments
    too) element for element - and the <Menu> of a menu path found or made.
*/

#include "menu/menudocument.h"

#include <QTest>

namespace
{
// As kmenuedit writes it (QDomDocument, one space): a deleted menu inside
// another, the categories' order, a menu of its own.
const QByteArray kKmenueditFile =
    "<!DOCTYPE Menu PUBLIC '-//freedesktop//DTD Menu 1.0//EN' 'http://www.freedesktop.org/standards/menu-spec/menu-1.0.dtd'>\n"
    "<Menu>\n"
    " <Menu>\n"
    "  <Name>Old Tools</Name>\n"
    "  <Menu>\n"
    "   <Name>Programs</Name>\n"
    "   <Deleted/>\n"
    "  </Menu>\n"
    "  <Deleted/>\n"
    " </Menu>\n"
    " <Menu>\n"
    "  <Name>Games</Name>\n"
    "  <Include>\n"
    "   <Filename>org.kde.kpat.desktop</Filename>\n"
    "  </Include>\n"
    " </Menu>\n"
    " <Layout>\n"
    "  <Merge type=\"menus\"/>\n"
    "  <Menuname>Development</Menuname>\n"
    "  <Menuname>Games</Menuname>\n"
    " </Layout>\n"
    "</Menu>\n";
}

class TestMenuDocument : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void aKmenueditFileComesBackUnchanged()
    {
        const auto document = MenuDocument::parse(kKmenueditFile);
        QVERIFY(document);
        QCOMPARE(document->serialize(), kKmenueditFile);
    }

    void aNewFileIsAMenuDocument()
    {
        const QByteArray written = MenuDocument().serialize();
        QVERIFY2(written.startsWith("<!DOCTYPE Menu PUBLIC '-//freedesktop//DTD Menu 1.0//EN'"), written.constData());
        const auto back = MenuDocument::parse(written);
        QVERIFY(back);
        QCOMPARE(back->root().tagName(), QStringLiteral("Menu"));
        QVERIFY(!back->root().hasChildNodes());
    }

    // Elements AppGrid does not know, and comments, stay where they were.
    void whatItDoesNotEditStays()
    {
        const QByteArray file =
            "<Menu><!-- mine --><Menu><Name>Games</Name><OnlyUnallocated/><Exclude><And><Category>Game</Category></And></Exclude>"
            "<X-Unknown a=\"1\">text</X-Unknown></Menu><DefaultLayout show_empty=\"true\"><Merge type=\"all\"/></DefaultLayout></Menu>";
        auto document = MenuDocument::parse(file);
        QVERIFY(document);
        document->ensureMenu(QStringLiteral("Office/"));
        const auto back = MenuDocument::parse(document->serialize());
        QVERIFY(back);
        const QDomElement games = back->menu(QStringLiteral("Games/"));
        QVERIFY(!games.firstChildElement(QStringLiteral("OnlyUnallocated")).isNull());
        QCOMPARE(games.firstChildElement(QStringLiteral("Exclude")).firstChildElement(QStringLiteral("And")).text(), QStringLiteral("Game"));
        QCOMPARE(games.firstChildElement(QStringLiteral("X-Unknown")).attribute(QStringLiteral("a")), QStringLiteral("1"));
        QCOMPARE(back->root().firstChild().nodeType(), QDomNode::CommentNode);
        QCOMPARE(back->root().firstChildElement(QStringLiteral("DefaultLayout")).attribute(QStringLiteral("show_empty")), QStringLiteral("true"));
        QVERIFY(!back->menu(QStringLiteral("Office/")).isNull());
    }

    // No XML, or no menu: nothing to edit, so the file is never written over.
    void notAMenuFileIsRefused()
    {
        QVERIFY(!MenuDocument::parse("<Menu><Name>Games</Menu>"));
        QVERIFY(!MenuDocument::parse("<Other/>"));
        QVERIFY(!MenuDocument::parse(QByteArray()));
    }

    void aMenuIsFoundByItsPath()
    {
        const auto document = MenuDocument::parse(kKmenueditFile);
        QVERIFY(document);
        QCOMPARE(document->menu(QString()), document->root());
        QCOMPARE(MenuDocument::childText(document->menu(QStringLiteral("Old Tools/Programs/")), QStringLiteral("Name")), QStringLiteral("Programs"));
        QCOMPARE(document->menu(QStringLiteral("Old Tools/Programs")), document->menu(QStringLiteral("Old Tools/Programs/")));
        QVERIFY(document->menu(QStringLiteral("Office/")).isNull());
        QVERIFY(document->menu(QStringLiteral("Games/Arcade/")).isNull());
    }

    // ensureMenu makes what is missing once, under what is there.
    void aMenuIsMadeOnce()
    {
        auto document = MenuDocument::parse(kKmenueditFile);
        QVERIFY(document);
        const QDomElement arcade = document->ensureMenu(QStringLiteral("Games/Arcade/"));
        QCOMPARE(arcade.parentNode().toElement(), document->menu(QStringLiteral("Games/")));
        QCOMPARE(document->ensureMenu(QStringLiteral("Games/Arcade")), arcade);
        int games = 0;
        for (QDomElement menu = document->root().firstChildElement(QStringLiteral("Menu")); !menu.isNull();
             menu = menu.nextSiblingElement(QStringLiteral("Menu"))) {
            games += MenuDocument::childText(menu, QStringLiteral("Name")) == QLatin1String("Games") ? 1 : 0;
        }
        QCOMPARE(games, 1);
        QCOMPARE(document->ensureMenu(QString()), document->root());
    }

    // A copy is its own document: editing it leaves the original as it was
    // (QDomDocument's own copies share their nodes).
    void aCopyIsADocumentOfItsOwn()
    {
        const auto original = MenuDocument::parse(kKmenueditFile);
        QVERIFY(original);
        MenuDocument copy = *original;
        copy.ensureMenu(QStringLiteral("Office/"));
        MenuDocument assigned;
        assigned = *original;
        assigned.ensureMenu(QStringLiteral("Graphics/"));
        QCOMPARE(original->serialize(), kKmenueditFile);
        QVERIFY(!copy.menu(QStringLiteral("Office/")).isNull());
        QVERIFY(copy.menu(QStringLiteral("Graphics/")).isNull());
        QVERIFY(!assigned.menu(QStringLiteral("Graphics/")).isNull());
        QVERIFY(assigned.menu(QStringLiteral("Office/")).isNull());
    }

    // A menu named twice, at any level: all of them, in the file's order.
    void everyMenuOfAPath()
    {
        const auto document = MenuDocument::parse(
            "<Menu><Menu><Name>Games</Name><Menu><Name>Arcade</Name><Deleted/></Menu></Menu>"
            "<Menu><Name>Office</Name></Menu>"
            "<Menu><Name>Games</Name><Menu><Name>Arcade</Name><NotDeleted/></Menu><Menu><Name>Arcade</Name></Menu></Menu></Menu>");
        QVERIFY(document);
        QCOMPARE(document->menus(QStringLiteral("Games/")).size(), 2);
        const auto arcade = document->menus(QStringLiteral("Games/Arcade/"));
        QCOMPARE(arcade.size(), 3);
        QVERIFY(!arcade.at(0).firstChildElement(QStringLiteral("Deleted")).isNull());
        QVERIFY(!arcade.at(1).firstChildElement(QStringLiteral("NotDeleted")).isNull());
        QCOMPARE(document->menus(QString()), QList<QDomElement>{document->root()});
        QVERIFY(document->menus(QStringLiteral("Graphics/")).isEmpty());
    }

    // A menu under the second of two of a name is there: KDE merges them,
    // so it is found, and not made a second time.
    void aMenuUnderTheSecondOfTwo()
    {
        auto document = MenuDocument::parse("<Menu><Menu><Name>Games</Name></Menu><Menu><Name>Games</Name><Menu><Name>Arcade</Name></Menu></Menu></Menu>");
        QVERIFY(document);
        const QDomElement arcade = document->menu(QStringLiteral("Games/Arcade/"));
        QVERIFY(!arcade.isNull());
        QCOMPARE(document->ensureMenu(QStringLiteral("Games/Arcade/")), arcade);
        QCOMPARE(document->menus(QStringLiteral("Games/Arcade/")).size(), 1);
    }

    // The menus marked to take only unallocated apps: the last mark of a
    // path wins, a later file's after an earlier one's.
    void theUnallocatedMarks()
    {
        const auto system = MenuDocument::parse(
            "<Menu><Name>Applications</Name><Menu><Name>Applications</Name><OnlyUnallocated/></Menu>"
            "<Menu><Name>Games</Name><OnlyUnallocated/><NotOnlyUnallocated/><Menu><Name>More</Name><OnlyUnallocated/></Menu></Menu></Menu>");
        QVERIFY(system);
        const auto marks = system->unallocatedMarks();
        QCOMPARE(marks.value(QStringLiteral("Applications/")), true);
        QCOMPARE(marks.value(QStringLiteral("Games/")), false);
        QCOMPARE(marks.value(QStringLiteral("Games/More/")), true);
        const auto user = MenuDocument::parse("<Menu><Menu><Name>Applications</Name><NotOnlyUnallocated/></Menu></Menu>");
        QCOMPARE(user->unallocatedMarks(marks).value(QStringLiteral("Applications/")), false);
        QCOMPARE(user->unallocatedMarks(marks).value(QStringLiteral("Games/More/")), true);
    }

    void theMovesAreRead()
    {
        const auto document = MenuDocument::parse(
            "<Menu><Move><Old>Games</Old><New>Utilities/Games</New></Move><Move><Old>Broken</Old></Move>"
            "<Menu><Name>A</Name><Move><Old>x</Old><New>y</New></Move></Menu>"
            "<Move><Old> Office/ </Old><New>Work/Office/</New></Move></Menu>");
        QVERIFY(document);
        const auto moves = document->moves();
        // In the file's order; kmenuedit's, inside a menu, relative to it.
        QCOMPARE(moves.size(), 3);
        QCOMPARE(moves.at(0).from, QStringLiteral("Games/"));
        QCOMPARE(moves.at(0).to, QStringLiteral("Utilities/Games/"));
        QCOMPARE(moves.at(1).from, QStringLiteral("A/x/"));
        QCOMPARE(moves.at(1).to, QStringLiteral("A/y/"));
        QCOMPARE(moves.at(2).from, QStringLiteral("Office/"));
        QCOMPARE(moves.at(2).to, QStringLiteral("Work/Office/"));
        QCOMPARE(moves.at(2).element.tagName(), QStringLiteral("Move"));
    }

    void pathsAreNormalized()
    {
        QCOMPARE(MenuDocument::normalizedPath(QStringLiteral("Games/Arcade")), QStringLiteral("Games/Arcade/"));
        QCOMPARE(MenuDocument::normalizedPath(QStringLiteral("/Games//Arcade/")), QStringLiteral("Games/Arcade/"));
        QCOMPARE(MenuDocument::normalizedPath(QString()), QString());
        QCOMPARE(MenuDocument::normalizedPath(QStringLiteral("/")), QString());
    }
};

QTEST_GUILESS_MAIN(TestMenuDocument)

#include "test_menudocument.moc"
