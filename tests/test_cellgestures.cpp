/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    CellGestures under a cell's MouseArea, with input as a window gets it
    (QTest through the window system, not the QML TestCase's mouse helpers,
    which did not show this): a left click reaches the cell's MouseArea and a
    press moved past the threshold drags. With the gestures stacked above
    the MouseArea, no left click opened an app, by mouse or touchpad.
*/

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
    // A cell as AppIconDelegate builds it - its MouseArea, then the
    // CellGestures - or, @p folder, as FolderCell does: TapHandlers on the
    // cell instead of a MouseArea.
    static QByteArray cellQml(bool folder)
    {
        const QByteArray clicks = folder ? "        TapHandler { acceptedButtons: Qt.LeftButton; onTapped: parent.parent.clicks.push(\"left\") }\n"
                                           "        TapHandler { acceptedButtons: Qt.RightButton; onTapped: parent.parent.clicks.push(\"right\") }\n"
                                         : "        MouseArea {\n"
                                           "            anchors.fill: parent\n"
                                           "            acceptedButtons: Qt.LeftButton | Qt.RightButton\n"
                                           "            onClicked: mouse => parent.parent.clicks.push(mouse.button === Qt.LeftButton ? \"left\" : \"right\")\n"
                                           "        }\n";
        const QByteArray widgets = QUrl::fromLocalFile(QStringLiteral(APPGRID_WIDGETS_DIR)).toString().toUtf8();
        return "import QtQuick\n"
               "import \"" + widgets + "\"\n"
               "Item {\n"
               "    width: 200; height: 200\n"
               "    property var clicks: []\n"
               "    property bool dragged: false\n"
               "    Item {\n"
               "        width: 100; height: 100\n"
            + clicks
            + "        CellGestures {\n"
               "            onDraggingChanged: if (dragging) parent.parent.dragged = true\n"
               "        }\n"
               "    }\n"
               "}\n";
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
    void init()
    {
        const bool folder = QByteArray(QTest::currentDataTag()) == "folder";
        m_view = std::make_unique<QQuickView>();
        QQmlComponent component(m_view->engine());
        component.setData(cellQml(folder), QUrl::fromLocalFile(QStringLiteral(APPGRID_WIDGETS_DIR "/cell.qml")));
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

    void aMovedPressDrags_data()
    {
        cells();
    }
    void aMovedPressDrags()
    {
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
