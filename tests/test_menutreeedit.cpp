/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    MenuTreeModel's edits of apps (docs/menu-editing.md): editable only with
    the setting and a store; each one edit of the user's menu file, through
    MenuStore, and shown at once on the tree and the rows. In QStandardPaths'
    test mode: never the user's own menu. That KSycoca reads the files the
    same way is test_menuspec's.
*/

#include "menu/menudocument.h"
#include "menu/menustore.h"
#include "menu/menutree.h"
#include "menu/menutreemodel.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

using namespace MenuTree;

namespace
{
// Games/ -> chess, pac; Office/ (a package's .directory) -> writer, and pac
// in both.
Node sample()
{
    return build({RawFolder{QStringLiteral("Games/"), QStringLiteral("Games"), QString()},
                  RawFolder{QStringLiteral("Office/"), QStringLiteral("Office"), QString(), QStringLiteral("pkg-office.directory")}},
                 {RawApp{QStringLiteral("Games/"), AppLeaf{QStringLiteral("chess.desktop"), QStringLiteral("Chess")}},
                  RawApp{QStringLiteral("Games/"), AppLeaf{QStringLiteral("pac.desktop"), QStringLiteral("Pac")}},
                  RawApp{QStringLiteral("Office/"), AppLeaf{QStringLiteral("writer.desktop"), QStringLiteral("Writer")}},
                  RawApp{QStringLiteral("Office/"), AppLeaf{QStringLiteral("pac.desktop"), QStringLiteral("Pac")}}});
}

QStringList rowsOf(const MenuTreeModel &model)
{
    QStringList out;
    for (int row = 0; row < model.rowCount(); ++row) {
        out << model.data(model.index(row), AbstractGroupedModel::StorageIdRole).toString();
    }
    return out;
}
}

class TestMenuTreeEdit : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_system;

    static QByteArray menuFile()
    {
        QFile file(MenuStore().menuFile());
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    }

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        // The system's menu files the test's own, for every test: none of
        // the host's (/etc/xdg/menus) read, whatever runs first. Its own
        // prefix: not the session's (plasma-).
        QVERIFY(QDir().mkpath(m_system.path() + QStringLiteral("/config/menus")));
        qputenv("XDG_CONFIG_DIRS", (m_system.path() + QStringLiteral("/config")).toUtf8());
        qputenv("XDG_MENU_PREFIX", "appgrid-menutreeedit-");
        // A package's .directory for Office, translated.
        qputenv("XDG_DATA_DIRS", (m_system.path() + QStringLiteral("/data")).toUtf8());
        QVERIFY(QDir().mkpath(m_system.path() + QStringLiteral("/data/desktop-directories")));
        QFile package(m_system.path() + QStringLiteral("/data/desktop-directories/pkg-office.directory"));
        QVERIFY(package.open(QIODevice::WriteOnly));
        package.write("[Desktop Entry]\nType=Directory\nName=Office\nName[de]=Büro\n");
        package.close();
        // One file for several groups, as a package's "More".
        QFile more(m_system.path() + QStringLiteral("/data/desktop-directories/pkg-more.directory"));
        QVERIFY(more.open(QIODevice::WriteOnly));
        more.write("[Desktop Entry]\nType=Directory\nName=More\nIcon=more\n");
    }

    void init()
    {
        const MenuStore store;
        QFile::remove(store.menuFile());
        QDir(store.statesFolder()).removeRecursively();
        QDir(store.directoriesFolder()).removeRecursively();
    }

    void cleanupTestCase()
    {
        init();
    }

    // Editable with the setting and a store, not with one alone; an edit
    // while not editable changes nothing.
    void editableWithTheSettingAndAStore()
    {
        MenuStore store;
        MenuTreeModel model;
        model.setTree(sample());
        QSignalSpy changed(&model, &AbstractGroupedModel::editableChanged);
        QVERIFY(!model.isEditable());
        model.setAllowEditing(true);
        QVERIFY(!model.isEditable());
        QVERIFY(!model.moveApps({QStringLiteral("chess.desktop")}, QStringLiteral("Games/"), QStringLiteral("Office/")));
        model.setStore(&store);
        QVERIFY(model.isEditable());
        model.setAllowEditing(false);
        QVERIFY(!model.isEditable());
        QCOMPARE(changed.count(), 3);
        QVERIFY(!model.moveApps({QStringLiteral("chess.desktop")}, QStringLiteral("Games/"), QStringLiteral("Office/")));
        QVERIFY(!QFile::exists(store.menuFile()));
    }

    // Moved: written as MenuEdits writes it, and shown at once - in the
    // tree, and in the rows of the folder shown.
    void anAppMoves()
    {
        MenuStore store;
        MenuTreeModel model;
        model.setTree(sample());
        model.setStore(&store);
        model.setAllowEditing(true);
        model.enterFolder(QStringLiteral("Games/"));
        QCOMPARE(rowsOf(model), (QStringList{QStringLiteral("chess.desktop"), QStringLiteral("pac.desktop")}));
        QVERIFY(model.moveApps({QStringLiteral("chess.desktop")}, QStringLiteral("Games/"), QStringLiteral("Office/")));
        QCOMPARE(rowsOf(model), QStringList{QStringLiteral("pac.desktop")});
        QCOMPARE(model.placesOf(QStringLiteral("chess.desktop")), QStringList{QStringLiteral("Office/")});
        const auto written = MenuDocument::parse(menuFile());
        QVERIFY(written);
        QCOMPARE(MenuDocument::childText(written->menu(QStringLiteral("Games/")).firstChildElement(QStringLiteral("Exclude")), QStringLiteral("Filename")),
                 QStringLiteral("chess.desktop"));
        QCOMPARE(MenuDocument::childText(written->menu(QStringLiteral("Office/")).firstChildElement(QStringLiteral("Include")), QStringLiteral("Filename")),
                 QStringLiteral("chess.desktop"));
        // Several at once: one edit, one state.
        QVERIFY(model.moveApps({QStringLiteral("pac.desktop"), QStringLiteral("writer.desktop")}, QStringLiteral("Office/"), QStringLiteral("Games/")));
        QCOMPARE(model.placesOf(QStringLiteral("writer.desktop")), QStringList{QStringLiteral("Games/")});
        QCOMPARE(store.savedStates().size(), 1);
        // Nothing to do: nothing written.
        QVERIFY(!model.moveApps({}, QStringLiteral("Games/"), QStringLiteral("Office/")));
        QVERIFY(!model.moveApps({QStringLiteral("pac.desktop")}, QStringLiteral("Games/"), QStringLiteral("Games")));
        QVERIFY(!model.moveApps({QStringLiteral("pac.desktop")}, QStringLiteral("Games/"), QStringLiteral("Nowhere/")));
        // Not where it is said to be: nothing written, nothing shown.
        const QByteArray before = menuFile();
        QVERIFY(!model.moveApps({QStringLiteral("chess.desktop")}, QStringLiteral("Games/"), QStringLiteral("Office/")));
        QCOMPARE(menuFile(), before);
        QCOMPARE(model.placesOf(QStringLiteral("chess.desktop")), QStringList{QStringLiteral("Office/")});
    }

    void anAppIsCopied()
    {
        MenuStore store;
        MenuTreeModel model;
        model.setTree(sample());
        model.setStore(&store);
        model.setAllowEditing(true);
        QVERIFY(model.copyApps({QStringLiteral("chess.desktop")}, QStringLiteral("Office/")));
        QCOMPARE(model.placesOf(QStringLiteral("chess.desktop")), (QStringList{QStringLiteral("Games/"), QStringLiteral("Office/")}));
        model.enterFolder(QStringLiteral("Office/"));
        QVERIFY(rowsOf(model).contains(QStringLiteral("chess.desktop")));
    }

    // A group whose menu mixes groups and apps (kmenuedit's "Sort All by
    // Name"): reordering its apps keeps each group where it was. Written as
    // groups first, then apps, the mix was lost in every launcher.
    void reorderedAppsKeepTheGroupsMix()
    {
        MenuStore store;
        MenuTreeModel model;
        // Games: chess, the Arcade group, pac - in that order.
        RawFolder games{QStringLiteral("Games/"), QStringLiteral("Games"), QString()};
        games.position = 0;
        RawFolder arcade{QStringLiteral("Games/Arcade/"), QStringLiteral("Arcade"), QString()};
        arcade.position = 1;
        model.setTree(build({games, arcade},
                            {RawApp{QStringLiteral("Games/"), AppLeaf{QStringLiteral("chess.desktop"), QStringLiteral("Chess")}},
                             RawApp{QStringLiteral("Games/"), AppLeaf{QStringLiteral("pac.desktop"), QStringLiteral("Pac")}}}));
        model.setStore(&store);
        model.setAllowEditing(true);
        QVERIFY(model.placeApps(QStringLiteral("Games/"), {QStringLiteral("pac.desktop"), QStringLiteral("chess.desktop")}));
        const auto written = MenuDocument::parse(menuFile());
        QVERIFY(written);
        QStringList layout;
        const QDomElement element = written->menu(QStringLiteral("Games/")).firstChildElement(QStringLiteral("Layout"));
        for (QDomElement entry = element.firstChildElement(); !entry.isNull(); entry = entry.nextSiblingElement()) {
            if (entry.tagName() != QLatin1String("Merge")) {
                layout << entry.text();
            }
        }
        QCOMPARE(layout, (QStringList{QStringLiteral("pac.desktop"), QStringLiteral("Arcade"), QStringLiteral("chess.desktop")}));
    }

    // The same for a group moved among its siblings (a tab moved): the apps
    // keep their places in the mix, the groups trade theirs.
    void aPlacedGroupKeepsTheMix()
    {
        MenuStore store;
        MenuTreeModel model;
        // Games: chess, Arcade, pac, Board - in that order.
        RawFolder games{QStringLiteral("Games/"), QStringLiteral("Games"), QString()};
        games.position = 0;
        RawFolder arcade{QStringLiteral("Games/Arcade/"), QStringLiteral("Arcade"), QString()};
        arcade.position = 1;
        RawFolder board{QStringLiteral("Games/Board/"), QStringLiteral("Board"), QString()};
        board.position = 3;
        model.setTree(build({games, arcade, board},
                            {RawApp{QStringLiteral("Games/"), AppLeaf{QStringLiteral("chess.desktop"), QStringLiteral("Chess")}},
                             RawApp{QStringLiteral("Games/"), AppLeaf{QStringLiteral("pac.desktop"), QStringLiteral("Pac")}}}));
        model.setStore(&store);
        model.setAllowEditing(true);
        QVERIFY(model.placeGroup(QStringLiteral("Games/Board/"), QStringLiteral("Games/Arcade/")));
        const auto written = MenuDocument::parse(menuFile());
        QVERIFY(written);
        QStringList layout;
        const QDomElement element = written->menu(QStringLiteral("Games/")).firstChildElement(QStringLiteral("Layout"));
        for (QDomElement entry = element.firstChildElement(); !entry.isNull(); entry = entry.nextSiblingElement()) {
            if (entry.tagName() != QLatin1String("Merge")) {
                layout << entry.text();
            }
        }
        QCOMPARE(layout, (QStringList{QStringLiteral("chess.desktop"), QStringLiteral("Board"), QStringLiteral("pac.desktop"), QStringLiteral("Arcade")}));
    }

    // A group moved in from another has no place there yet - its old one
    // was the other's: placed then, the groups go first, then the apps,
    // not into slots of the old parent.
    void aGroupMovedInHasNoPlaceYet()
    {
        MenuStore store;
        MenuTreeModel model;
        RawFolder games{QStringLiteral("Games/"), QStringLiteral("Games"), QString()};
        games.position = 0;
        RawFolder arcade{QStringLiteral("Games/Arcade/"), QStringLiteral("Arcade"), QString()};
        arcade.position = 1;
        RawFolder office{QStringLiteral("Office/"), QStringLiteral("Office"), QString()};
        office.position = 1;
        RawFolder tools{QStringLiteral("Office/Tools/"), QStringLiteral("Tools"), QString()};
        tools.position = 2;
        model.setTree(build({games, arcade, office, tools},
                            {RawApp{QStringLiteral("Games/"), AppLeaf{QStringLiteral("chess.desktop"), QStringLiteral("Chess")}},
                             RawApp{QStringLiteral("Games/"), AppLeaf{QStringLiteral("pac.desktop"), QStringLiteral("Pac")}},
                             RawApp{QStringLiteral("Office/Tools/"), AppLeaf{QStringLiteral("calc.desktop"), QStringLiteral("Calc")}}}));
        model.setStore(&store);
        model.setAllowEditing(true);
        QCOMPARE(model.moveGroup(QStringLiteral("Office/Tools/"), QStringLiteral("Games/")), QStringLiteral("Games/Tools/"));
        QVERIFY(model.placeGroup(QStringLiteral("Games/Tools/"), QStringLiteral("Games/Arcade/")));
        const auto written = MenuDocument::parse(menuFile());
        QVERIFY(written);
        QStringList layout;
        const QDomElement element = written->menu(QStringLiteral("Games/")).firstChildElement(QStringLiteral("Layout"));
        for (QDomElement entry = element.firstChildElement(); !entry.isNull(); entry = entry.nextSiblingElement()) {
            if (entry.tagName() != QLatin1String("Merge")) {
                layout << entry.text();
            }
        }
        QCOMPARE(layout, (QStringList{QStringLiteral("Tools"), QStringLiteral("Arcade"), QStringLiteral("chess.desktop"), QStringLiteral("pac.desktop")}));
    }

    // Where KDE puts an app new to a group, it is shown at once: by name in
    // a group with no order of its own, after the others in one with an
    // order, which then lists it.
    void anAppNewToAGroupIsShownWhereKdePutsIt()
    {
        MenuStore store;
        MenuTreeModel model;
        model.setTree(sample());
        model.setStore(&store);
        model.setAllowEditing(true);
        QVERIFY(model.copyApps({QStringLiteral("chess.desktop")}, QStringLiteral("Office/")));
        model.enterFolder(QStringLiteral("Office/"));
        QCOMPARE(rowsOf(model), (QStringList{QStringLiteral("chess.desktop"), QStringLiteral("pac.desktop"), QStringLiteral("writer.desktop")}));
        QVERIFY(!model.hasOwnOrder(QStringLiteral("Office/")));
        QVERIFY(model.placeApps(QStringLiteral("Games/"), {QStringLiteral("pac.desktop"), QStringLiteral("chess.desktop")}));
        QVERIFY(model.moveAppsUnder({QStringLiteral("writer.desktop")}, QString(), QStringLiteral("Games/")));
        model.goBack();
        model.enterFolder(QStringLiteral("Games/"));
        QCOMPARE(rowsOf(model), (QStringList{QStringLiteral("pac.desktop"), QStringLiteral("chess.desktop"), QStringLiteral("writer.desktop")}));
        const auto written = MenuDocument::parse(menuFile());
        QVERIFY(written);
        QStringList layout;
        const QDomElement element = written->menu(QStringLiteral("Games/")).firstChildElement(QStringLiteral("Layout"));
        for (QDomElement entry = element.firstChildElement(); !entry.isNull(); entry = entry.nextSiblingElement()) {
            layout << (entry.tagName() == QLatin1String("Merge") ? entry.attribute(QStringLiteral("type")) : entry.text());
        }
        QCOMPARE(layout,
                 (QStringList{QStringLiteral("menus"),
                              QStringLiteral("pac.desktop"),
                              QStringLiteral("chess.desktop"),
                              QStringLiteral("writer.desktop"),
                              QStringLiteral("files")}));
        // Moved into an ordered group: after its apps too. Already there: not
        // listed twice.
        QVERIFY(model.placeApps(QStringLiteral("Office/"), {QStringLiteral("pac.desktop"), QStringLiteral("chess.desktop")}));
        QVERIFY(model.moveApps({QStringLiteral("writer.desktop")}, QStringLiteral("Games/"), QStringLiteral("Office/")));
        QVERIFY(model.copyApps({QStringLiteral("chess.desktop"), QStringLiteral("writer.desktop")}, QStringLiteral("Office/")));
        model.goBack();
        model.enterFolder(QStringLiteral("Office/"));
        QCOMPARE(rowsOf(model), (QStringList{QStringLiteral("pac.desktop"), QStringLiteral("chess.desktop"), QStringLiteral("writer.desktop")}));
        const auto again = MenuDocument::parse(menuFile());
        QVERIFY(again);
        QStringList office;
        const QDomElement officeLayout = again->menu(QStringLiteral("Office/")).firstChildElement(QStringLiteral("Layout"));
        for (QDomElement entry = officeLayout.firstChildElement(); !entry.isNull(); entry = entry.nextSiblingElement()) {
            office << (entry.tagName() == QLatin1String("Merge") ? entry.attribute(QStringLiteral("type")) : entry.text());
        }
        QCOMPARE(office,
                 (QStringList{QStringLiteral("menus"),
                              QStringLiteral("pac.desktop"),
                              QStringLiteral("chess.desktop"),
                              QStringLiteral("writer.desktop"),
                              QStringLiteral("files")}));
    }

    // Out of a folder only while the app is in another: out of its last it
    // would leave the menu.
    void anAppIsRemovedOnlyWhileElsewhereToo()
    {
        MenuStore store;
        MenuTreeModel model;
        model.setTree(sample());
        model.setStore(&store);
        model.setAllowEditing(true);
        QVERIFY(!model.removeApps({QStringLiteral("chess.desktop")}, QStringLiteral("Games/")));
        QVERIFY(!QFile::exists(store.menuFile()));
        QVERIFY(model.removeApps({QStringLiteral("chess.desktop"), QStringLiteral("pac.desktop")}, QStringLiteral("Games/")));
        QCOMPARE(model.placesOf(QStringLiteral("pac.desktop")), QStringList{QStringLiteral("Office/")});
        QCOMPARE(model.placesOf(QStringLiteral("chess.desktop")), QStringList{QStringLiteral("Games/")});
    }

    // A file the store will not write over: nothing shown either.
    void aRefusedWriteShowsNothing()
    {
        MenuStore store;
        QVERIFY(QDir().mkpath(QFileInfo(store.menuFile()).path()));
        QFile broken(store.menuFile());
        QVERIFY(broken.open(QIODevice::WriteOnly));
        broken.write("<Menu><Name>Games</Menu>");
        broken.close();
        MenuTreeModel model;
        model.setTree(sample());
        model.setStore(&store);
        model.setAllowEditing(true);
        QVERIFY(!model.moveApps({QStringLiteral("chess.desktop")}, QStringLiteral("Games/"), QStringLiteral("Office/")));
        QCOMPARE(model.placesOf(QStringLiteral("chess.desktop")), QStringList{QStringLiteral("Games/")});
    }

    // Made in the folder shown, with the apps picked moved in; shown at once.
    void aGroupIsMade()
    {
        MenuStore store;
        MenuTreeModel model;
        model.setTree(sample());
        model.setStore(&store);
        model.setAllowEditing(true);
        model.enterFolder(QStringLiteral("Games/"));
        const QString path =
            model.createGroup(QStringLiteral("Games/"), QStringLiteral("Retro/80s"), {QStringLiteral("pac.desktop"), QStringLiteral("x.desktop")});
        QCOMPARE(path, QStringLiteral("Games/Retro-80s/"));
        QCOMPARE(model.placesOf(QStringLiteral("pac.desktop")), (QStringList{QStringLiteral("Games/Retro-80s/"), QStringLiteral("Office/")}));
        QCOMPARE(rowsOf(model), (QStringList{QString(), QStringLiteral("chess.desktop")}));
        QCOMPARE(model.folderIdAt(0), path);
        QCOMPARE(model.data(model.index(0), Qt::DisplayRole).toString(), QStringLiteral("Retro/80s"));
        const auto written = MenuDocument::parse(menuFile());
        QCOMPARE(MenuDocument::childText(written->menu(path), QStringLiteral("Directory")), QStringLiteral("Retro-80s.directory"));
        QFile file(store.directoriesFolder() + QStringLiteral("/Retro-80s.directory"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        QVERIFY(file.readAll().contains("Name=Retro/80s"));
        // The state before it does not hold its file.
        QVERIFY(!QFile::exists(store.statesFolder() + QLatin1Char('/') + store.savedStates().constLast().id
                               + QStringLiteral("/desktop-directories/Retro-80s.directory")));
        // A taken name: the next free one.
        QCOMPARE(model.createGroup(QStringLiteral("Games/"), QStringLiteral("Retro/80s")), QStringLiteral("Games/Retro-80s-2/"));
        QCOMPARE(model.createGroup(QStringLiteral("Games/"), QStringLiteral("  ")), QString());
        // With an icon: in its file and shown at once.
        const QString iconed = model.createGroup(QStringLiteral("Games/"), QStringLiteral("Arcade"), {}, QStringLiteral("joystick"));
        QFile arcade(store.directoriesFolder() + QStringLiteral("/Arcade.directory"));
        QVERIFY(arcade.open(QIODevice::ReadOnly));
        QVERIFY(arcade.readAll().contains("Icon=joystick"));
        const QVariantList groups = model.groups();
        const auto arcadeGroup = std::find_if(groups.cbegin(), groups.cend(), [&](const QVariant &group) {
            return group.toMap().value(QStringLiteral("path")).toString() == iconed;
        });
        QVERIFY(arcadeGroup != groups.cend());
        QCOMPARE(arcadeGroup->toMap().value(QStringLiteral("icon")).toString(), QStringLiteral("joystick"));
    }

    // Renamed and given an icon: the package's file copied without its
    // translations; the name shown at once, the open folder's too.
    void aGroupIsRenamed()
    {
        MenuStore store;
        MenuTreeModel model;
        model.setTree(sample());
        model.setStore(&store);
        model.setAllowEditing(true);
        model.enterFolder(QStringLiteral("Office/"));
        QSignalSpy path(&model, &MenuTreeModel::pathChanged);
        QVERIFY(model.editGroup(QStringLiteral("Office/"), QStringLiteral("Work"), QString()));
        QCOMPARE(model.currentFolderName(), QStringLiteral("Work"));
        QVERIFY(!path.isEmpty());
        QVERIFY(model.editGroup(QStringLiteral("Office/"), QString(), QStringLiteral("briefcase")));
        QFile copy(store.directoriesFolder() + QStringLiteral("/pkg-office.directory"));
        QVERIFY(copy.open(QIODevice::ReadOnly));
        const QByteArray text = copy.readAll();
        QVERIFY2(text.contains("Name=Work") && !text.contains("Name[de]") && text.contains("Icon=briefcase"), text.constData());
        QVERIFY(!model.editGroup(QString(), QStringLiteral("Root"), QString()));
        QVERIFY(!model.editGroup(QStringLiteral("Nowhere/"), QStringLiteral("X"), QString()));
    }

    // Moved into another group: its new path, its sub-groups along, the
    // open folder following it; not into itself.
    void aGroupMoves()
    {
        MenuStore store;
        MenuTreeModel model;
        model.setTree(sample());
        model.setStore(&store);
        model.setAllowEditing(true);
        QCOMPARE(model.createGroup(QStringLiteral("Games/"), QStringLiteral("Arcade"), {QStringLiteral("pac.desktop")}), QStringLiteral("Games/Arcade/"));
        model.enterFolder(QStringLiteral("Games/"));
        QCOMPARE(model.moveGroup(QStringLiteral("Games/"), QStringLiteral("Games/")), QString());
        QCOMPARE(model.moveGroup(QStringLiteral("Games/"), QStringLiteral("Office/")), QStringLiteral("Office/Games/"));
        QCOMPARE(model.currentPath(), QStringLiteral("Office/Games/"));
        QCOMPARE(model.placesOf(QStringLiteral("chess.desktop")), QStringList{QStringLiteral("Office/Games/")});
        QVERIFY(model.placesOf(QStringLiteral("pac.desktop")).contains(QStringLiteral("Office/Games/Arcade/")));
        QCOMPARE(model.moveGroup(QStringLiteral("Office/"), QStringLiteral("Office/Games/")), QString());
        QCOMPARE(MenuDocument::parse(menuFile())->moves().size(), 1);
    }

    // Deleted: gone at once, the open folder inside it shows its parent.
    void aGroupIsDeleted()
    {
        MenuStore store;
        MenuTreeModel model;
        model.setTree(sample());
        model.setStore(&store);
        model.setAllowEditing(true);
        model.enterFolder(QStringLiteral("Games/"));
        QVERIFY(model.deleteGroup(QStringLiteral("Games/")));
        QCOMPARE(model.currentPath(), QString());
        QCOMPARE(model.placesOf(QStringLiteral("chess.desktop")), QStringList());
        QVERIFY(!MenuDocument::parse(menuFile())->menu(QStringLiteral("Games/")).firstChildElement(QStringLiteral("Deleted")).isNull());
        QVERIFY(!model.deleteGroup(QString()));
    }

    // Back to the system's: the file's entries and the package's renamed
    // copy go; a group of its own keeps its file. Sorted: no layout of its own.
    void aGroupIsRestoredAndSorted()
    {
        MenuStore store;
        MenuTreeModel model;
        model.setTree(sample());
        model.setStore(&store);
        model.setAllowEditing(true);
        // Untouched: nothing to restore.
        QVERIFY(!model.isChangedGroup(QStringLiteral("Office/")));
        QVERIFY(model.editGroup(QStringLiteral("Office/"), QStringLiteral("Work"), QString()));
        QVERIFY(model.isChangedGroup(QStringLiteral("Office/")));
        QVERIFY(!model.isChangedGroup(QStringLiteral("Games/")));
        QVERIFY(model.moveApps({QStringLiteral("chess.desktop")}, QStringLiteral("Games/"), QStringLiteral("Office/")));
        QVERIFY(model.restoreGroup(QStringLiteral("Office/")));
        QVERIFY(!model.isChangedGroup(QStringLiteral("Office/")));
        QVERIFY(!QFile::exists(store.directoriesFolder() + QStringLiteral("/pkg-office.directory")));
        QVERIFY(MenuDocument::parse(menuFile())->menus(QStringLiteral("Office/")).isEmpty());
        const QString own = model.createGroup(QString(), QStringLiteral("Mine"));
        QVERIFY(model.restoreGroup(own));
        QVERIFY(QFile::exists(store.directoriesFolder() + QStringLiteral("/Mine.directory")));
        QVERIFY(model.sortGroup(QStringLiteral("Games/")));
        QVERIFY(MenuDocument::parse(menuFile())->menu(QStringLiteral("Games/")).firstChildElement(QStringLiteral("Layout")).isNull());
    }

    // Dragged: the rows move live, an app among the apps and a group among
    // the groups; on commit the order is written and kept.
    void theOrderByDragging()
    {
        MenuStore store;
        MenuTreeModel model;
        model.setTree(sample());
        model.setStore(&store);
        model.setAllowEditing(true);
        QCOMPARE(model.createGroup(QStringLiteral("Games/"), QStringLiteral("Arcade")), QStringLiteral("Games/Arcade/"));
        model.enterFolder(QStringLiteral("Games/"));
        // Arcade, chess, pac.
        QCOMPARE(rowsOf(model), (QStringList{QString(), QStringLiteral("chess.desktop"), QStringLiteral("pac.desktop")}));
        QSignalSpy dragging(&model, &MenuTreeModel::draggingChanged);
        QVERIFY(model.beginDrag(2));
        QVERIFY(model.isDragging());
        // Over the group: kept among the apps.
        model.dragTo(0);
        QCOMPARE(model.dragRow(), 1);
        QCOMPARE(rowsOf(model), (QStringList{QString(), QStringLiteral("pac.desktop"), QStringLiteral("chess.desktop")}));
        QVERIFY(!model.hasOwnOrder(QStringLiteral("Games/")));
        model.commitDrag();
        QVERIFY(!model.isDragging());
        QCOMPARE(dragging.count(), 2);
        // An order set by hand: what Sort A-Z would throw away.
        QVERIFY(model.hasOwnOrder(QStringLiteral("Games/")));
        QVERIFY(!model.hasOwnOrder(QStringLiteral("Office/")));
        const auto written = MenuDocument::parse(menuFile());
        QStringList layout;
        const QDomElement element = written->menu(QStringLiteral("Games/")).firstChildElement(QStringLiteral("Layout"));
        for (QDomElement entry = element.firstChildElement(); !entry.isNull(); entry = entry.nextSiblingElement()) {
            layout << (entry.tagName() == QLatin1String("Merge") ? entry.attribute(QStringLiteral("type")) : entry.text());
        }
        QCOMPARE(layout,
                 (QStringList{QStringLiteral("menus"),
                              QStringLiteral("Arcade"),
                              QStringLiteral("pac.desktop"),
                              QStringLiteral("chess.desktop"),
                              QStringLiteral("files")}));
        // Kept on the tree: a rebuild of the rows has the same order.
        model.goBack();
        model.enterFolder(QStringLiteral("Games/"));
        QCOMPARE(rowsOf(model), (QStringList{QString(), QStringLiteral("pac.desktop"), QStringLiteral("chess.desktop")}));
    }

    void aDragCancelledAndByKeys()
    {
        MenuStore store;
        MenuTreeModel model;
        model.setTree(sample());
        model.setStore(&store);
        model.setAllowEditing(true);
        model.enterFolder(QStringLiteral("Games/"));
        QVERIFY(model.beginDrag(0));
        model.dragTo(1);
        model.cancelDrag();
        QCOMPARE(rowsOf(model), (QStringList{QStringLiteral("chess.desktop"), QStringLiteral("pac.desktop")}));
        QVERIFY(!QFile::exists(store.menuFile()));
        QVERIFY(model.moveEntry(1, 0));
        QCOMPARE(rowsOf(model), (QStringList{QStringLiteral("pac.desktop"), QStringLiteral("chess.desktop")}));
        QVERIFY(!model.moveEntry(0, 0));
    }

    // Not editable, or rows of two menus: nothing to drag.
    void noDragWhereNoOrderCanBeWritten()
    {
        MenuStore store;
        MenuTreeModel model;
        model.setTree(sample());
        model.setStore(&store);
        model.enterFolder(QStringLiteral("Games/"));
        QVERIFY(!model.beginDrag(0));
        model.setAllowEditing(true);
        model.setRootPath(QStringLiteral("Games/"), true);
        QVERIFY(!model.beginDrag(0));
        model.showRootApps();
        QVERIFY(!model.beginDrag(0));
    }

    // The gestures' interface (AbstractGroupedModel), on the folder shown.
    void theGesturesInterface()
    {
        MenuStore store;
        MenuTreeModel model;
        model.setTree(sample());
        model.setStore(&store);
        model.setAllowEditing(true);
        AbstractGroupedModel &grouped = model;
        QVERIFY(grouped.nestedGroups());
        model.enterFolder(QStringLiteral("Games/"));
        const QString made = grouped.createFolderFromMembers({QStringLiteral("pac.desktop")});
        QCOMPARE(made, QStringLiteral("Games/New Category/"));
        QCOMPARE(grouped.folderOfMember(QStringLiteral("pac.desktop")), made);
        QCOMPARE(grouped.folderOfMember(QStringLiteral("chess.desktop")), QStringLiteral("Games/"));
        QCOMPARE(grouped.folderOfMember(QStringLiteral("writer.desktop")), QString());
        grouped.addToFolder(made, QStringLiteral("chess.desktop"));
        QCOMPARE(model.placesOf(QStringLiteral("chess.desktop")), QStringList{made});
        model.goBack();
        QVERIFY(grouped.moveFolderInto(QStringLiteral("Games/"), QStringLiteral("Office/")));
        QVERIFY(!grouped.moveFolderInto(QStringLiteral("Office/"), QStringLiteral("Office/Games/")));
        QVERIFY(model.placesOf(QStringLiteral("chess.desktop")).contains(QStringLiteral("Office/Games/New Category/")));
    }

    // "Lost & Found" (MenuStore::unallocatedMenus) takes no app moved or
    // copied in - it would leave the menu - and says so to the gestures.
    void noAppIntoAMenuThatTakesNone()
    {
        QFile system(m_system.path() + QStringLiteral("/config/menus/appgrid-menutreeedit-applications.menu"));
        QVERIFY(system.open(QIODevice::WriteOnly));
        system.write("<Menu><Name>Applications</Name><Menu><Name>Office</Name><OnlyUnallocated/></Menu></Menu>");
        system.close();
        MenuStore store;
        MenuTreeModel model;
        model.setStore(&store);
        model.setTree(sample());
        model.setAllowEditing(true);
        QVERIFY(!model.acceptsApps(QStringLiteral("Office/")));
        QVERIFY(model.acceptsApps(QStringLiteral("Games")));
        QVERIFY(!model.moveApps({QStringLiteral("chess.desktop")}, QStringLiteral("Games/"), QStringLiteral("Office/")));
        QVERIFY(!model.copyApps({QStringLiteral("chess.desktop")}, QStringLiteral("Office")));
        // Nor into a new group inside it.
        QVERIFY(model.createGroup(QStringLiteral("Office/"), QStringLiteral("Letters"), {QStringLiteral("writer.desktop")}).isEmpty());
        // Not deleted: the apps of no category would leave every menu.
        QVERIFY(!model.canDeleteGroup(QStringLiteral("Office")));
        QVERIFY(!model.deleteGroup(QStringLiteral("Office/")));
        QVERIFY(model.canDeleteGroup(QStringLiteral("Games/")));
        QVERIFY(!QFile::exists(store.menuFile()));
        // Out of it, and a group into it, still.
        QVERIFY(model.moveApps({QStringLiteral("writer.desktop")}, QStringLiteral("Office/"), QStringLiteral("Games/")));
        QCOMPARE(model.moveGroup(QStringLiteral("Games/"), QStringLiteral("Office/")), QStringLiteral("Office/Games/"));
        QVERIFY(model.canDeleteGroup(QStringLiteral("Office/Games/")));
        QFile::remove(system.fileName());
    }

    // Every group, for the menus' "Move to": by path, name and depth, and
    // whether it takes apps.
    void everyGroupForTheMenus()
    {
        MenuStore store;
        MenuTreeModel model;
        model.setTree(sample());
        model.setStore(&store);
        model.setAllowEditing(true);
        QCOMPARE(model.createGroup(QStringLiteral("Games/"), QStringLiteral("Arcade")), QStringLiteral("Games/Arcade/"));
        const QVariantList groups = model.groups();
        QStringList seen;
        for (const QVariant &group : groups) {
            const QVariantMap g = group.toMap();
            seen << g.value(QStringLiteral("path")).toString() + QLatin1Char(':') + g.value(QStringLiteral("name")).toString() + QLatin1Char(':')
                    + QString::number(g.value(QStringLiteral("depth")).toInt()) + QLatin1Char(':')
                    + (g.value(QStringLiteral("takesApps")).toBool() ? u'y' : u'n');
        }
        QCOMPARE(seen, (QStringList{QStringLiteral("Games/:Games:1:y"), QStringLiteral("Games/Arcade/:Arcade:2:y"), QStringLiteral("Office/:Office:1:y")}));
    }

    // For a group's menu: how many apps leave the menu with it (its groups'
    // too, each once), and whether it is the user's own (no default).
    void aGroupsCountAndOwner()
    {
        MenuStore store;
        MenuTreeModel model;
        model.setTree(sample());
        model.setStore(&store);
        model.setAllowEditing(true);
        const QString own = model.createGroup(QStringLiteral("Games/"), QStringLiteral("Arcade"), {QStringLiteral("pac.desktop")});
        QVERIFY(model.copyApps({QStringLiteral("chess.desktop")}, own));
        QCOMPARE(model.appCount(QStringLiteral("Games/")), 2);
        QCOMPARE(model.appCount(own), 2);
        QCOMPARE(model.appCount(QStringLiteral("Nowhere/")), 0);
        QVERIFY(model.isOwnGroup(own));
        QVERIFY(!model.isOwnGroup(QStringLiteral("Office/")));
        QVERIFY(!model.isOwnGroup(QStringLiteral("Games/")));
        // A package's file copied for a rename is still no group of one's own.
        QVERIFY(model.editGroup(QStringLiteral("Office/"), QStringLiteral("Work"), QString()));
        QVERIFY(!model.isOwnGroup(QStringLiteral("Office/")));
    }

    // "Edit…": the name and the icon in one edit (one write, one state);
    // what is unchanged or empty left as it is; nothing changed, nothing
    // written.
    void aGroupIsEditedInOne()
    {
        MenuStore store;
        MenuTreeModel model;
        model.setTree(sample());
        model.setStore(&store);
        model.setAllowEditing(true);
        QVERIFY(!model.editGroup(QStringLiteral("Office/"), QStringLiteral("Office"), QString()));
        QVERIFY(!QFile::exists(store.menuFile()));
        QVERIFY(model.editGroup(QStringLiteral("Office/"), QStringLiteral("Work"), QStringLiteral("briefcase")));
        QFile copy(store.directoriesFolder() + QStringLiteral("/pkg-office.directory"));
        QVERIFY(copy.open(QIODevice::ReadOnly));
        const QByteArray text = copy.readAll();
        QVERIFY2(text.contains("Name=Work") && text.contains("Icon=briefcase"), text.constData());
        QCOMPARE(store.savedStates().size(), 1);
        // The icon alone: the name kept.
        QVERIFY(model.editGroup(QStringLiteral("Office/"), QString(), QStringLiteral("folder-red")));
        model.enterFolder(QStringLiteral("Office/"));
        QCOMPARE(model.currentFolderName(), QStringLiteral("Work"));
    }

    // A tab's Move Left / Move Right and its drag: a group placed before a
    // sibling (or last), the parent's order written as KDE's <Layout> and
    // shown at once; nothing when it is there already, or not a sibling.
    // A group moved says where from and where to: the launcher's start
    // category follows it.
    void aMoveIsTold()
    {
        MenuStore store;
        MenuTreeModel model;
        model.setTree(sample());
        model.setStore(&store);
        model.setAllowEditing(true);
        QSignalSpy moved(&model, &MenuTreeModel::groupMoved);
        QCOMPARE(model.moveGroup(QStringLiteral("Games/"), QStringLiteral("Office/")), QStringLiteral("Office/Games/"));
        QCOMPARE(moved.count(), 1);
        QCOMPARE(moved.at(0).at(0).toString(), QStringLiteral("Games/"));
        QCOMPARE(moved.at(0).at(1).toString(), QStringLiteral("Office/Games/"));
        QVERIFY(model.moveGroup(QStringLiteral("Nowhere/"), QStringLiteral("Office/")).isEmpty());
        QCOMPARE(moved.count(), 1);
    }

    void aGroupIsPlaced()
    {
        MenuStore store;
        MenuTreeModel model;
        model.setTree(sample());
        model.setStore(&store);
        model.setAllowEditing(true);
        const auto order = [&model]() {
            QStringList paths;
            for (const QVariant &group : model.groups()) {
                paths << group.toMap().value(QStringLiteral("path")).toString();
            }
            return paths;
        };
        QVERIFY(!model.placeGroup(QStringLiteral("Games/"), QStringLiteral("Office/")));
        QVERIFY(!model.placeGroup(QStringLiteral("Office/"), QString()));
        QVERIFY(!model.placeGroup(QStringLiteral("Games/"), QStringLiteral("Nowhere/")));
        QVERIFY(!model.placeGroup(QStringLiteral("Office/"), QStringLiteral("Nowhere/")));
        QVERIFY(!QFile::exists(store.menuFile()));
        QSignalSpy tabs(&model, &MenuTreeModel::categoriesChanged);
        QVERIFY(model.placeGroup(QStringLiteral("Office"), QStringLiteral("Games")));
        QCOMPARE(order(), (QStringList{QStringLiteral("Office/"), QStringLiteral("Games/")}));
        // The tabs follow at once: their order, a new name - told once,
        // and not for a step into a group.
        QCOMPARE(tabs.count(), 1);
        model.enterFolder(QStringLiteral("Games/"));
        model.goBack();
        QCOMPARE(tabs.count(), 1);
        QVERIFY(model.editGroup(QStringLiteral("Games/"), QStringLiteral("Spiele"), QStringLiteral("joystick")));
        const QVariantList categories = model.categories();
        QCOMPARE(categories.size(), 2);
        QCOMPARE(categories.at(0).toMap().value(QStringLiteral("path")).toString(), QStringLiteral("Office/"));
        QCOMPARE(categories.at(1).toMap().value(QStringLiteral("name")).toString(), QStringLiteral("Spiele"));
        QCOMPARE(categories.at(1).toMap().value(QStringLiteral("icon")).toString(), QStringLiteral("joystick"));
        const auto written = MenuDocument::parse(menuFile());
        QStringList layout;
        const QDomElement element = written->menu(QString()).firstChildElement(QStringLiteral("Layout"));
        for (QDomElement entry = element.firstChildElement(); !entry.isNull(); entry = entry.nextSiblingElement()) {
            layout << (entry.tagName() == QLatin1String("Merge") ? entry.attribute(QStringLiteral("type")) : entry.text());
        }
        QCOMPARE(layout, (QStringList{QStringLiteral("menus"), QStringLiteral("Office"), QStringLiteral("Games"), QStringLiteral("files")}));
        // Last, inside a group too.
        model.createGroup(QStringLiteral("Games/"), QStringLiteral("A"));
        model.createGroup(QStringLiteral("Games/"), QStringLiteral("B"));
        QVERIFY(model.placeGroup(QStringLiteral("Games/A/"), QString()));
        QCOMPARE(order(), (QStringList{QStringLiteral("Office/"), QStringLiteral("Games/"), QStringLiteral("Games/B/"), QStringLiteral("Games/A/")}));
        QVERIFY(!model.placeGroup(QStringLiteral("Games/A/"), QStringLiteral("Office/")));
    }

    // The edits of a sitting share the state saved before the first of
    // them; the launcher closed, the next edit saves another. The list is
    // the menus to go back to: not the one that is the menu now.
    void theEditsOfASittingShareAState()
    {
        MenuStore store;
        MenuTreeModel model;
        model.setTree(sample());
        model.setStore(&store);
        model.setAllowEditing(true);
        QVERIFY(model.moveApps({QStringLiteral("chess.desktop")}, QStringLiteral("Games/"), QStringLiteral("Office/")));
        QVERIFY(model.editGroup(QStringLiteral("Games/"), QStringLiteral("Spiele"), QString()));
        QVERIFY(model.copyApps({QStringLiteral("writer.desktop")}, QStringLiteral("Games/")));
        QVariantList states = model.savedStates();
        QCOMPARE(states.size(), 1);
        const QVariantMap first = states.constFirst().toMap();
        QVERIFY(first.value(QStringLiteral("first")).toBool());
        QCOMPARE(first.keys(), (QStringList{QStringLiteral("first"), QStringLiteral("id"), QStringLiteral("when")}));
        model.endEditPhase();
        QVERIFY(model.copyApps({QStringLiteral("chess.desktop")}, QStringLiteral("Games/")));
        states = model.savedStates();
        QCOMPARE(states.size(), 2);
        // Back to the first: the menu before saved.
        QVERIFY(model.restoreState(first.value(QStringLiteral("id")).toString()));
        states = model.savedStates();
        // The first one listed still, though it is the live menu now (owner
        // 2026-12-20: it went from the list).
        QCOMPARE(states.size(), 3);
        QVERIFY(states.constLast().toMap().value(QStringLiteral("first")).toBool());
        // The menu after the second sitting: the live one now, not listed.
        QVERIFY(model.restoreState(states.constFirst().toMap().value(QStringLiteral("id")).toString()));
        states = model.savedStates();
        QVERIFY(states.constLast().toMap().value(QStringLiteral("first")).toBool());
        // Restoring the first, the live menu: nothing to do, done.
        QVERIFY(model.restoreState(first.value(QStringLiteral("id")).toString()));
        const int listed = model.savedStates().size();
        QVERIFY(model.restoreState(first.value(QStringLiteral("id")).toString()));
        QCOMPARE(model.savedStates().size(), listed);
        QVERIFY(!model.restoreState(QStringLiteral("no-such-state")));
    }

    // "Move from Both Categories to": an app in several groups under the
    // scope ends in the target alone there - one edit; others outside the
    // scope kept; already so: nothing written.
    void anAppIsMovedOutOfAllUnderTheScope()
    {
        MenuStore store;
        MenuTreeModel model;
        model.setTree(sample());
        model.setStore(&store);
        model.setAllowEditing(true);
        QVERIFY(!model.moveAppsUnder({QStringLiteral("chess.desktop")}, QString(), QStringLiteral("Games/")));
        QVERIFY(!QFile::exists(store.menuFile()));
        // pac: in Games and Office. Under the whole menu, into Office alone.
        QVERIFY(model.moveAppsUnder({QStringLiteral("pac.desktop")}, QString(), QStringLiteral("Office/")));
        QCOMPARE(model.placesOf(QStringLiteral("pac.desktop")), QStringList{QStringLiteral("Office/")});
        // Under Games only: Office, outside it, kept.
        QVERIFY(model.copyApps({QStringLiteral("pac.desktop")}, QStringLiteral("Games/")));
        model.createGroup(QStringLiteral("Games/"), QStringLiteral("Arcade"));
        QVERIFY(model.moveAppsUnder({QStringLiteral("pac.desktop")}, QStringLiteral("Games/"), QStringLiteral("Games/Arcade/")));
        QCOMPARE(model.placesOf(QStringLiteral("pac.desktop")), (QStringList{QStringLiteral("Games/Arcade/"), QStringLiteral("Office/")}));
    }

    // An app dragged along the sections: its group's apps in the order
    // given, its groups kept first in theirs; already so: nothing written.
    void aGroupsAppsArePlaced()
    {
        MenuStore store;
        MenuTreeModel model;
        model.setTree(sample());
        model.setStore(&store);
        model.setAllowEditing(true);
        QVERIFY(!model.placeApps(QStringLiteral("Games/"), {QStringLiteral("chess.desktop")}));
        QVERIFY(!QFile::exists(store.menuFile()));
        model.createGroup(QStringLiteral("Games/"), QStringLiteral("Arcade"));
        QVERIFY(model.placeApps(QStringLiteral("Games/"), {QStringLiteral("pac.desktop"), QStringLiteral("chess.desktop"), QStringLiteral("nowhere.desktop")}));
        model.enterFolder(QStringLiteral("Games/"));
        QCOMPARE(rowsOf(model), (QStringList{QString(), QStringLiteral("pac.desktop"), QStringLiteral("chess.desktop")}));
        const auto written = MenuDocument::parse(menuFile());
        QStringList layout;
        const QDomElement element = written->menu(QStringLiteral("Games/")).firstChildElement(QStringLiteral("Layout"));
        for (QDomElement entry = element.firstChildElement(); !entry.isNull(); entry = entry.nextSiblingElement()) {
            layout << (entry.tagName() == QLatin1String("Merge") ? entry.attribute(QStringLiteral("type")) : entry.text());
        }
        QCOMPARE(layout,
                 (QStringList{QStringLiteral("menus"),
                              QStringLiteral("Arcade"),
                              QStringLiteral("pac.desktop"),
                              QStringLiteral("chess.desktop"),
                              QStringLiteral("files")}));
    }

    // An app the order does not list - hidden in AppGrid, so the sections do
    // not show it - keeps its place: it went to the end with every drag.
    void anUnlistedAppKeepsItsPlace()
    {
        MenuStore store;
        MenuTreeModel model;
        model.setTree(sample());
        model.setStore(&store);
        model.setAllowEditing(true);
        QVERIFY(model.copyApps({QStringLiteral("writer.desktop")}, QStringLiteral("Games/")));
        model.enterFolder(QStringLiteral("Games/"));
        QCOMPARE(rowsOf(model), (QStringList{QStringLiteral("chess.desktop"), QStringLiteral("pac.desktop"), QStringLiteral("writer.desktop")}));
        // pac hidden: the sections show chess, writer; writer dragged first.
        QVERIFY(model.placeApps(QStringLiteral("Games/"), {QStringLiteral("writer.desktop"), QStringLiteral("chess.desktop")}));
        QCOMPARE(rowsOf(model), (QStringList{QStringLiteral("writer.desktop"), QStringLiteral("pac.desktop"), QStringLiteral("chess.desktop")}));
    }

    // Two groups named by one file (a package's "More" in two categories):
    // editing one gives it a file of its own, the other keeps the shared
    // one; restored, its own file goes and it shows the shared one again
    // (edited in place, every "More" was renamed).
    void aSharedDirectoryFileIsNotEditedForAll()
    {
        using MenuTree::RawFolder;
        MenuStore store;
        MenuTreeModel model;
        model.setTree(
            MenuTree::build({RawFolder{QStringLiteral("Games/"), QStringLiteral("Games"), QString()},
                             RawFolder{QStringLiteral("Games/More/"), QStringLiteral("More"), QStringLiteral("more"), QStringLiteral("pkg-more.directory")},
                             RawFolder{QStringLiteral("Office/"), QStringLiteral("Office"), QString()},
                             RawFolder{QStringLiteral("Office/More/"), QStringLiteral("More"), QStringLiteral("more"), QStringLiteral("pkg-more.directory")}},
                            {}));
        model.setStore(&store);
        model.setAllowEditing(true);
        QVERIFY(model.editGroup(QStringLiteral("Games/More/"), QStringLiteral("Mehr Spiele"), QString()));
        QVERIFY2(!QFile::exists(store.directoriesFolder() + QStringLiteral("/pkg-more.directory")), "the shared file untouched");
        QFile own(store.directoriesFolder() + QStringLiteral("/Games-More.directory"));
        QVERIFY(own.open(QIODevice::ReadOnly));
        const QByteArray text = own.readAll();
        own.close();
        QVERIFY2(text.contains("Name=Mehr Spiele") && text.contains("Icon=more"), text.constData());
        const auto written = MenuDocument::parse(menuFile());
        QCOMPARE(MenuDocument::childText(written->menu(QStringLiteral("Games/More/")), QStringLiteral("Directory")), QStringLiteral("Games-More.directory"));
        QVERIFY(written->menu(QStringLiteral("Office/More/")).isNull());
        // Restored: the shared file again, its own gone.
        QVERIFY(model.restoreGroup(QStringLiteral("Games/More/")));
        QVERIFY(!QFile::exists(store.directoriesFolder() + QStringLiteral("/Games-More.directory")));
    }

    // A drag let go where it began writes nothing; an app hidden in
    // AppGrid keeps its place in the order written - for every other
    // launcher (it went first).
    void aDragKeepsWhatIsNotShown()
    {
        using MenuTree::RawApp;
        using MenuTree::RawFolder;
        MenuStore store;
        MenuTreeModel model;
        model.setTree(MenuTree::build({RawFolder{QStringLiteral("Games/"), QStringLiteral("Games"), QString()}},
                                      {RawApp{QStringLiteral("Games/"), MenuTree::AppLeaf{QStringLiteral("a.desktop"), QStringLiteral("A")}},
                                       RawApp{QStringLiteral("Games/"), MenuTree::AppLeaf{QStringLiteral("h.desktop"), QStringLiteral("H")}},
                                       RawApp{QStringLiteral("Games/"), MenuTree::AppLeaf{QStringLiteral("b.desktop"), QStringLiteral("B")}},
                                       RawApp{QStringLiteral("Games/"), MenuTree::AppLeaf{QStringLiteral("c.desktop"), QStringLiteral("C")}}}));
        model.setStore(&store);
        model.setAllowEditing(true);
        model.setHiddenApps({QStringLiteral("h.desktop")});
        model.enterFolder(QStringLiteral("Games/"));
        QCOMPARE(rowsOf(model), (QStringList{QStringLiteral("a.desktop"), QStringLiteral("b.desktop"), QStringLiteral("c.desktop")}));
        // Where it began: nothing written.
        QVERIFY(model.beginDrag(0));
        model.dragTo(2);
        model.dragTo(0);
        model.commitDrag();
        QVERIFY(!QFile::exists(store.menuFile()));
        // c first: the hidden h keeps its place, after the first.
        QVERIFY(model.beginDrag(2));
        model.dragTo(0);
        model.commitDrag();
        const auto written = MenuDocument::parse(menuFile());
        QStringList layout;
        const QDomElement element = written->menu(QStringLiteral("Games/")).firstChildElement(QStringLiteral("Layout"));
        for (QDomElement entry = element.firstChildElement(); !entry.isNull(); entry = entry.nextSiblingElement()) {
            layout << (entry.tagName() == QLatin1String("Merge") ? entry.attribute(QStringLiteral("type")) : entry.text());
        }
        QCOMPARE(layout,
                 (QStringList{QStringLiteral("menus"),
                              QStringLiteral("c.desktop"),
                              QStringLiteral("h.desktop"),
                              QStringLiteral("a.desktop"),
                              QStringLiteral("b.desktop"),
                              QStringLiteral("files")}));
    }

    // An app dragged into another section: moved (or added) and put in its
    // place in one edit.
    void appsArePutInOneEdit()
    {
        MenuStore store;
        MenuTreeModel model;
        model.setTree(sample());
        model.setStore(&store);
        model.setAllowEditing(true);
        QVERIFY(model.putApps({QStringLiteral("chess.desktop")},
                              QStringLiteral("Games/"),
                              QStringLiteral("Office/"),
                              {QStringLiteral("pac.desktop"), QStringLiteral("chess.desktop"), QStringLiteral("writer.desktop")},
                              false));
        model.enterFolder(QStringLiteral("Office/"));
        QCOMPARE(rowsOf(model), (QStringList{QStringLiteral("pac.desktop"), QStringLiteral("chess.desktop"), QStringLiteral("writer.desktop")}));
        QCOMPARE(model.placesOf(QStringLiteral("chess.desktop")), QStringList{QStringLiteral("Office/")});
        // Written as shown, for every launcher.
        QStringList layout;
        const QDomElement element = MenuDocument::parse(menuFile())->menu(QStringLiteral("Office/")).firstChildElement(QStringLiteral("Layout"));
        for (QDomElement entry = element.firstChildElement(); !entry.isNull(); entry = entry.nextSiblingElement()) {
            if (entry.tagName() != QLatin1String("Merge")) {
                layout << entry.text();
            }
        }
        QCOMPARE(layout, (QStringList{QStringLiteral("pac.desktop"), QStringLiteral("chess.desktop"), QStringLiteral("writer.desktop")}));
        // Added: still where it was too.
        QVERIFY(model.putApps({QStringLiteral("writer.desktop")}, QString(), QStringLiteral("Games/"), {QStringLiteral("writer.desktop")}, true));
        QCOMPARE(model.placesOf(QStringLiteral("writer.desktop")), (QStringList{QStringLiteral("Games/"), QStringLiteral("Office/")}));
        QVERIFY(!model.putApps({QStringLiteral("nowhere.desktop")}, QStringLiteral("Games/"), QStringLiteral("Office/"), {}, false));
    }

    // A group without a .directory edited twice before KSycoca reads: the
    // second edit changes the file the first made, no second one left
    // named by nothing.
    void aGroupWithoutAFileIsEditedTwice()
    {
        MenuStore store;
        MenuTreeModel model;
        model.setTree(sample());
        model.setStore(&store);
        model.setAllowEditing(true);
        QVERIFY(model.editGroup(QStringLiteral("Games/"), QStringLiteral("Spiele"), QString()));
        QVERIFY(model.editGroup(QStringLiteral("Games/"), QString(), QStringLiteral("joystick")));
        const QStringList files = QDir(store.directoriesFolder()).entryList({QStringLiteral("*.directory")}, QDir::Files);
        QCOMPARE(files, QStringList{QStringLiteral("Spiele.directory")});
        QFile file(store.directoriesFolder() + QStringLiteral("/Spiele.directory"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QByteArray text = file.readAll();
        QVERIFY2(text.contains("Name=Spiele") && text.contains("Icon=joystick"), text.constData());
    }
};

QTEST_GUILESS_MAIN(TestMenuTreeEdit)

#include "test_menutreeedit.moc"
