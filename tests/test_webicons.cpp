/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    WebIcons' rules that need no network (#243): which frame of an icon
    file is taken, and where an icon is cached - one file name, whatever
    the host. Fetching runs in test_documentinfo, against a local server.
*/

#include "favorites/webicons.h"

#include <QBuffer>
#include <QImage>
#include <QStandardPaths>
#include <QTest>

namespace
{
QByteArray png(int side)
{
    QImage image(side, side, QImage::Format_ARGB32);
    image.fill(Qt::red);
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return bytes;
}
}

// An .ico file of PNG frames of these sides (as Windows Vista on write).
QByteArray icoOf(const QList<int> &sides)
{
    QByteArray head;
    QByteArray body;
    QDataStream h(&head, QIODevice::WriteOnly);
    h.setByteOrder(QDataStream::LittleEndian);
    h << quint16(0) << quint16(1) << quint16(sides.size());
    quint32 offset = 6 + 16 * sides.size();
    for (const int side : sides) {
        const QByteArray frame = png(side);
        h << quint8(side >= 256 ? 0 : side) << quint8(side >= 256 ? 0 : side) << quint8(0) << quint8(0) << quint16(1) << quint16(32) << quint32(frame.size())
          << offset;
        offset += frame.size();
        body += frame;
    }
    return head + body;
}

class TestWebIcons : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void theLargestFrameThatFits()
    {
        const QImage icon = WebIcons::decode(icoOf({16, 48, 32}));
        QCOMPARE(icon.width(), 48);
    }
    void aFrameThatFitsBeatsALargerOne()
    {
        QCOMPARE(WebIcons::decode(icoOf({512, 64})).width(), 64);
    }
    void aloneTooLargeIsScaledDown()
    {
        QCOMPARE(WebIcons::decode(png(512)).width(), WebIcons::kMaxSide);
    }
    void aTouchIconAsItIs()
    {
        QCOMPARE(WebIcons::decode(png(180)).width(), 180);
    }
    // Only the PNG and ICO decoders see a site's bytes: a valid image in
    // any other format is nothing.
    void otherFormatsAreNotDecoded()
    {
        QImage image(32, 32, QImage::Format_RGB32);
        image.fill(Qt::blue);
        for (const char *format : {"bmp", "ppm", "xpm"}) {
            QByteArray bytes;
            QBuffer buffer(&bytes);
            buffer.open(QIODevice::WriteOnly);
            QVERIFY(image.save(&buffer, format));
            QVERIFY2(WebIcons::decode(bytes).isNull(), format);
        }
    }
    void notAnImageIsNothing()
    {
        QVERIFY(WebIcons::decode(QByteArrayLiteral("<html>404</html>")).isNull());
        QVERIFY(WebIcons::decode(QByteArray()).isNull());
    }

    // One file in the cache directory whatever the host: no '/' or ':'
    // from it, a port and the scheme apart.
    void theCacheFileIsOneName_data()
    {
        QTest::addColumn<QString>("url");
        QTest::addColumn<QString>("file");
        QTest::newRow("host") << QStringLiteral("https://kde.org/x") << QStringLiteral("https_kde.org.png");
        QTest::newRow("port") << QStringLiteral("http://127.0.0.1:8080/") << QStringLiteral("http_127.0.0.1_8080.png");
        QTest::newRow("ipv6") << QStringLiteral("http://[::1]:8080/") << QStringLiteral("http___1_8080.png");
        QTest::newRow("idn") << QStringLiteral("https://bücher.de/") << QStringLiteral("https_xn--bcher-kva.de.png");
    }
    void theCacheFileIsOneName()
    {
        QFETCH(QString, url);
        QFETCH(QString, file);
        const QString path = WebIcons::cachePath(QUrl(url));
        QCOMPARE(path, QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/webicons/") + file);
    }
};

QTEST_GUILESS_MAIN(TestWebIcons)
#include "test_webicons.moc"
