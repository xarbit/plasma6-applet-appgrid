/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The icon's shadow: its shape in black, past its edges and fading.
*/

#include "ui/iconshadow.h"

#include <QIcon>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QTest>

class TestIconShadow : public QObject
{
    Q_OBJECT

private:
    static QPixmap square()
    {
        QPixmap pixmap(48, 48);
        pixmap.fill(Qt::white);
        return pixmap;
    }

private Q_SLOTS:
    void theShadowReachesPastTheIconAndFades_data()
    {
        QTest::addColumn<bool>("asFile");
        QTest::newRow("a QIcon") << false;
        QTest::newRow("a file") << true;
    }

    void theShadowReachesPastTheIconAndFades()
    {
        QFETCH(bool, asFile);
        QTemporaryDir dir;
        const QString file = dir.filePath(QStringLiteral("icon.png"));
        QVERIFY(square().save(file));

        QQuickWindow window;
        window.setColor(Qt::white);
        window.resize(100, 100);
        IconShadow shadow(window.contentItem());
        shadow.setPosition(QPointF(26, 26));
        shadow.setSize(QSizeF(48, 48));
        shadow.setIconSize(48);
        shadow.setSource(asFile ? QVariant(file) : QVariant(QIcon(square())));
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));

        const auto dark = [&window](int x) {
            return 255 - qGray(window.grabWindow().pixel(x, 50));
        };
        QTRY_VERIFY(dark(50) > 240); // under the icon: full
        const int edge = dark(25);
        const int further = dark(21);
        QVERIFY2(edge > further && further > 0 && edge < 200, qPrintable(QStringLiteral("%1 %2").arg(edge).arg(further)));
        QCOMPARE(dark(5), 0);

        // No icon, no shadow.
        shadow.setSource(QString());
        QTRY_COMPARE(dark(50), 0);
    }

    void oneShadowIsQuickToDraw()
    {
        QQuickWindow window;
        const QVariant icon = QIcon(square());
        QBENCHMARK {
            IconShadow shadow(window.contentItem());
            shadow.setIconSize(64);
            shadow.setSource(icon);
            shadow.ensurePolished();
        }
    }
};

QTEST_MAIN(TestIconShadow)
#include "test_iconshadow.moc"
