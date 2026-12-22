/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    A settings list's handle (ReorderGrip) with input as a window gets it:
    while a row is dragged, the pointer is the closed hand wherever it goes.
    It became the arrow and back as it crossed another row's check box or
    handle on the Actions page (#200).
*/

#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickView>
#include <QTest>

namespace
{
QQuickItem *findItem(QQuickItem *item, const QString &name)
{
    if (item->objectName() == name) {
        return item;
    }
    const QList<QQuickItem *> children = item->childItems();
    for (QQuickItem *child : children) {
        if (QQuickItem *found = findItem(child, name)) {
            return found;
        }
    }
    return nullptr;
}
}

class TestReorderGrip : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void theDraggedRowKeepsTheClosedHand()
    {
        const QByteArray config = QUrl::fromLocalFile(QStringLiteral(APPGRID_UI_DIR "/config")).toString().toUtf8();
        const QByteArray qml = "import QtQuick\n"
                               "import QtQuick.Controls as QQC2\n"
                               "import QtQuick.Layouts\n"
                               "import \""
            + config
            + "\"\n"
              "ReorderList {\n"
              "    id: list\n"
              "    width: 300; height: 300\n"
              "    Component.onCompleted: order.sync([\"a\", \"b\", \"c\", \"d\"])\n"
              "    delegate: Item {\n"
              "        id: slot\n"
              "        required property int index\n"
              "        required property string key\n"
              "        width: ListView.view.width\n"
              "        implicitHeight: item.implicitHeight\n"
              "        QQC2.ItemDelegate {\n"
              "            id: item\n"
              "            width: slot.width\n"
              "            contentItem: RowLayout {\n"
              "                ReorderGrip { objectName: \"grip_\" + slot.key; order: list.order; key: slot.key; row: slot.index; label: slot.key; listItem: item; listView: list }\n"
              "                QQC2.CheckBox { text: slot.key }\n"
              "            }\n"
              "        }\n"
              "    }\n"
              "}\n";
        QQuickView view;
        QQmlComponent component(view.engine());
        component.setData(qml, QUrl::fromLocalFile(QStringLiteral(APPGRID_UI_DIR "/config/test.qml")));
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));
        view.setContent(QUrl(), &component, component.create());
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        QQuickItem *grip = nullptr;
        QTRY_VERIFY((grip = findItem(view.rootObject(), QStringLiteral("grip_a"))) && grip->width() > 0);
        const QPoint start = grip->mapToScene(QPointF(grip->width() / 2, grip->height() / 2)).toPoint();

        QTest::mouseMove(&view, start);
        QTest::mousePress(&view, Qt::LeftButton, {}, start);
        QStringList shapes;
        const auto note = [&view, &shapes](const QString &where) {
            if (view.cursor().shape() != Qt::ClosedHandCursor) {
                shapes << where;
            }
        };
        // Down over the other rows, their handles and check boxes; held
        // still, and not quite still.
        for (int step = 1; step <= 40; ++step) {
            QTest::mouseMove(&view, start + QPoint(step % 3, step * 3));
            note(QStringLiteral("down %1").arg(step));
        }
        for (int i = 0; i < 10; ++i) {
            QTest::mouseMove(&view, start + QPoint(30 + i % 2, 120));
            QTest::qWait(20);
            note(QStringLiteral("held %1").arg(i));
        }
        QTest::mouseRelease(&view, Qt::LeftButton, {}, start + QPoint(30, 120));
        QVERIFY2(shapes.isEmpty(), qPrintable(QStringLiteral("not the closed hand at: ") + shapes.join(QStringLiteral(", "))));
    }
};

QTEST_MAIN(TestReorderGrip)
#include "test_reordergrip.moc"
