/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    A cell's pointer gestures with input as a window gets it (QTest through
    the window system, not the QML TestCase's mouse helpers, which did not
    show either bug): a left click opens, a right click and a long press are
    the menu, a press moved past the threshold drags. Before, no left click
    reached an app cell, and no mouse long press opened its menu.
*/

#include "core/qmltypes.h"

#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickView>
#include <QTest>

using namespace Qt::StringLiterals;

class TestCellGestures : public QObject
{
    Q_OBJECT

private:
    // The real app cell (AppIconDelegate) or, @p folder, the real folder
    // cell (FolderCell): both are GridCells now, a MouseArea and the
    // CellGestures - the folder case tested a stand-in with TapHandlers no
    // product file had (review 2026-12-27, F23-DS).
    static QByteArray cellQml(bool folder)
    {
        const QByteArray ui = QUrl::fromLocalFile(QStringLiteral(APPGRID_UI_DIR)).toString().toUtf8();
        const QByteArray cell = folder ? "    FolderCell {\n"
                                         "        width: 100; height: 100\n"
                                         "        folderId: \"f\"; folderName: \"Folder\"\n"
                                         "        cellStyle: look; dragSource: dragSource\n"
                                         "        onClicked: parent.clicks.push(\"left\")\n"
                                         "        onContextRequested: parent.clicks.push(\"right\")\n"
                                         "        onDraggingChanged: if (dragging) parent.dragged = true\n"
                                         "    }\n"
                                       : "    AppIconDelegate {\n"
                                         "        width: 100; height: 100\n"
                                         "        appName: \"App\"; appIcon: \"user-trash\"; storageId: \"app.desktop\"\n"
                                         "        cellStyle: look; dragSource: dragSource\n"
                                         "        onClicked: mouse => parent.clicks.push(mouse.button === Qt.LeftButton ? \"left\" : \"right\")\n"
                                         "        onDraggingChanged: if (dragging) parent.dragged = true\n"
                                         "    }\n";
        return "import QtQuick\n"
               "import \"" + ui + "/widgets\"\n"
               "import \"" + ui + "/controllers\"\n"
               "Item {\n"
               "    width: 200; height: 200\n"
               "    property var clicks: []\n"
               "    property bool dragged: false\n"
               "    CellStyle { id: look }\n"
               "    DragSource { id: dragSource }\n"
            + cell + "}\n";
    }

    std::unique_ptr<QQuickView> m_view;

    QQuickItem *root() const
    {
        return m_view->rootObject();
    }

    // The two kinds of cell; init() builds the one the row names.
    static void cells()
    {
        QTest::addColumn<bool>("folder");
        QTest::newRow("app") << false;
        QTest::newRow("folder") << true;
    }

private Q_SLOTS:
    void initTestCase()
    {
        AppGridQml::registerTypes();
    }

    void init()
    {
        const bool folder = QByteArray(QTest::currentDataTag()) == "folder";
        m_view = std::make_unique<QQuickView>();
        QQmlComponent component(m_view->engine());
        component.setData(cellQml(folder), QUrl::fromLocalFile(QStringLiteral(APPGRID_UI_DIR "/cell.qml")));
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));
        m_view->setContent(QUrl(), &component, component.create());
        QVERIFY(root());
        m_view->show();
        QVERIFY(QTest::qWaitForWindowExposed(m_view.get()));
    }

    void cleanup()
    {
        m_view.reset();
    }

    void leftAndRightClicksReachTheCell_data()
    {
        cells();
    }
    void leftAndRightClicksReachTheCell()
    {
        QTest::mouseClick(m_view.get(), Qt::LeftButton, {}, QPoint(50, 50));
        QTest::mouseClick(m_view.get(), Qt::RightButton, {}, QPoint(50, 50));
        QCOMPARE(root()->property("clicks").toStringList(), QStringList({u"left"_s, u"right"_s}));
    }

    // A long press with a mouse or touchpad is the menu (a touchscreen's
    // picks the cell up instead: tst_TouchGestures).
    void aLongPressIsTheMenu_data()
    {
        cells();
    }
    void aLongPressIsTheMenu()
    {
        // The pointer rests on the cell first, as a hand's does, so the
        // press comes with no jump from wherever QTest last left it.
        QTest::mouseMove(m_view.get(), QPoint(30, 70));
        QTest::mousePress(m_view.get(), Qt::LeftButton, {}, QPoint(30, 70));
        QTRY_COMPARE_WITH_TIMEOUT(root()->property("clicks").toStringList(), QStringList{u"right"_s}, 3000);
        QTest::mouseRelease(m_view.get(), Qt::LeftButton, {}, QPoint(30, 70));
        QCOMPARE(root()->property("clicks").toStringList(), QStringList{u"right"_s}); // and no click after it
    }

    void aMovedPressDrags_data()
    {
        cells();
    }
    void aMovedPressDrags()
    {
        QTest::mouseMove(m_view.get(), QPoint(50, 50));
        QTest::mousePress(m_view.get(), Qt::LeftButton, {}, QPoint(50, 50));
        for (int step = 1; step <= 10; ++step) {
            QTest::mouseMove(m_view.get(), QPoint(50 + step * 5, 50));
        }
        QTRY_VERIFY(root()->property("dragged").toBool());
        QTest::mouseRelease(m_view.get(), Qt::LeftButton, {}, QPoint(100, 50));
        QVERIFY(root()->property("clicks").toStringList().isEmpty()); // a drag is no click
    }
};

QTEST_MAIN(TestCellGestures)
#include "test_cellgestures.moc"
