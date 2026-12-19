/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    MenuTreeModel's edits of apps (docs/menu-editing.md): editable only with
    the setting and a store; each one edit of the user's menu file, through
    MenuStore, and shown at once on the tree and the rows. In QStandardPaths'
    test mode: never the user's own menu. That KSycoca reads the files the
    same way is test_menuspec's.
*/

#include "menudocument.h"
#include "menustore.h"
#include "menutree.h"
#include "menutreemodel.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>

using namespace MenuTree;

namespace
{
// Games/ -> chess, pac; Office/ -> writer, and pac in both.
Node sample()
{
    return build(
        {RawFolder{QStringLiteral("Games/"), QStringLiteral("Games"), QString()}, RawFolder{QStringLiteral("Office/"), QStringLiteral("Office"), QString()}},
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
    static QByteArray menuFile()
    {
        QFile file(MenuStore().menuFile());
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    }

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
    }

    void init()
    {
        const MenuStore store;
        QFile::remove(store.menuFile());
        QDir(store.statesFolder()).removeRecursively();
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
};

QTEST_GUILESS_MAIN(TestMenuTreeEdit)

#include "test_menutreeedit.moc"
