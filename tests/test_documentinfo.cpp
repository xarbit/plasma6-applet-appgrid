/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    DocumentInfo learns what KIO says changed (KDirNotify) at once, for the
    files it touches - deleted, trashed, renamed, moved away, restored, a
    directory gone - and nothing else (#243); it keeps at most kMaxKnown
    files. The notifications go over the session bus: a private one only
    (run-with-activities.sh).
*/

#include "documentinfo.h"

#include <KDirNotify>

#include <QBuffer>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>

#include <tuple>

class TestDocumentInfo : public QObject
{
    Q_OBJECT

    QString m_dir;

    QUrl file(const QString &name)
    {
        return QUrl::fromLocalFile(m_dir + QLatin1Char('/') + name);
    }
    static bool write(const QUrl &url)
    {
        QFile f(url.toLocalFile());
        return f.open(QIODevice::WriteOnly) && f.write("x") == 1;
    }
    // Known, as existing - learnt through KIO.
    static void learn(const QUrl &url)
    {
        DocumentInfo *info = DocumentInfo::instance();
        std::ignore = info->known(url);
        QTRY_VERIFY(info->known(url).has_value() && info->known(url)->exists);
    }
    static bool exists(const QUrl &url)
    {
        const auto info = DocumentInfo::instance()->known(url);
        return !info || info->exists;
    }
    // Deleted behind KIO's back, and still believed there: only a
    // notification (or revalidate) can tell.
    void deleteSilently(const QUrl &url)
    {
        QVERIFY(QFile::remove(url.toLocalFile()));
        QTest::qWait(300);
        QVERIFY(exists(url));
    }

private Q_SLOTS:
    void init()
    {
        if (!qEnvironmentVariableIsSet("APPGRID_TEST_PRIVATE_BUS")) {
            QSKIP("needs a session bus: run through run-with-activities.sh (private bus, throwaway home)");
        }
        m_dir = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/docinfo-")
            + QString::fromLatin1(QTest::currentTestFunction());
        QVERIFY(QDir().mkpath(m_dir));
    }

    void aRemovalIsLearntAtOnce()
    {
        const QUrl a = file(QStringLiteral("a.txt"));
        QVERIFY(write(a));
        learn(a);
        deleteSilently(a);
        OrgKdeKDirNotifyInterface::emitFilesRemoved({a});
        QTRY_VERIFY(!exists(a));
    }

    // Moved to the trash, then restored (Dolphin): gone, then back.
    void trashedAndRestored()
    {
        const QUrl a = file(QStringLiteral("a.txt"));
        QVERIFY(write(a));
        learn(a);
        deleteSilently(a);
        OrgKdeKDirNotifyInterface::emitFileMoved(a, QUrl(QStringLiteral("trash:/0-a.txt")));
        QTRY_VERIFY(!exists(a));
        QVERIFY(write(a));
        OrgKdeKDirNotifyInterface::emitFilesAdded(QUrl::fromLocalFile(m_dir));
        QTRY_VERIFY(exists(a));
    }

    void renamedAway()
    {
        const QUrl a = file(QStringLiteral("a.txt"));
        const QUrl b = file(QStringLiteral("b.txt"));
        QVERIFY(write(a));
        learn(a);
        QVERIFY(QFile::rename(a.toLocalFile(), b.toLocalFile()));
        QTest::qWait(300);
        QVERIFY(exists(a));
        OrgKdeKDirNotifyInterface::emitFileRenamed(a, b);
        QTRY_VERIFY(!exists(a));
    }

    // Its directory removed (with a trailing slash, as some senders write).
    void itsDirectoryGone()
    {
        const QUrl a = file(QStringLiteral("a.txt"));
        QVERIFY(write(a));
        learn(a);
        QVERIFY(QDir(m_dir).removeRecursively());
        QTest::qWait(300);
        QVERIFY(exists(a));
        OrgKdeKDirNotifyInterface::emitFilesRemoved({QUrl::fromLocalFile(m_dir + QLatin1Char('/'))});
        QTRY_VERIFY(!exists(a));
    }

    // Another file, a directory whose name this one's only starts with, or
    // one inside: not this file's business.
    void othersAreNotItsBusiness()
    {
        const QUrl a = file(QStringLiteral("a.txt"));
        QVERIFY(write(a));
        learn(a);
        deleteSilently(a);
        OrgKdeKDirNotifyInterface::emitFilesRemoved({file(QStringLiteral("other.txt")), QUrl::fromLocalFile(m_dir.chopped(1))});
        OrgKdeKDirNotifyInterface::emitFilesAdded(QUrl::fromLocalFile(m_dir + QStringLiteral("/sub")));
        QTest::qWait(500);
        QVERIFY(exists(a));
    }

    // A web link (#243) learns its favicon through KDE's favicon cache -
    // and asks the site for nothing else: the page itself is never
    // fetched or stat'ed.
    void aWebLinkLearnsItsFavicon()
    {
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        QStringList asked;
        QByteArray png;
        {
            QImage icon(16, 16, QImage::Format_ARGB32);
            icon.fill(Qt::red);
            QBuffer buffer(&png);
            buffer.open(QIODevice::WriteOnly);
            icon.save(&buffer, "PNG");
        }
        connect(&server, &QTcpServer::newConnection, this, [&server, &asked, png]() {
            QTcpSocket *socket = server.nextPendingConnection();
            connect(socket, &QTcpSocket::readyRead, socket, [socket, &asked, png]() {
                const QByteArray request = socket->readAll();
                const QList<QByteArray> words = request.split(' ');
                asked.append(QString::fromLatin1(words.value(1)));
                const bool icon = words.value(1) == "/favicon.ico";
                const QByteArray body = icon ? png : QByteArray("<html></html>");
                socket->write("HTTP/1.1 200 OK\r\nContent-Type: " + QByteArray(icon ? "image/png" : "text/html")
                              + "\r\nContent-Length: " + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body);
                socket->disconnectFromHost();
            });
        });
        const QUrl url(QStringLiteral("http://127.0.0.1:%1/some/page").arg(server.serverPort()));
        DocumentInfo *info = DocumentInfo::instance();
        std::ignore = info->known(url);
        QTRY_VERIFY_WITH_TIMEOUT(info->known(url).has_value() && !info->known(url)->icon.isEmpty(), 15000);
        QVERIFY(QFile::exists(info->known(url)->icon));
        QCOMPARE(asked, QStringList{QStringLiteral("/favicon.ico")});
    }

    // A site that cannot be reached: known, with no icon - the view's
    // fallback - and no error beyond that.
    void anUnreachableSiteHasNoFavicon()
    {
        QTcpServer closed;
        QVERIFY(closed.listen(QHostAddress::LocalHost));
        const quint16 port = closed.serverPort();
        closed.close();
        const QUrl url(QStringLiteral("http://127.0.0.1:%1/").arg(port));
        DocumentInfo *info = DocumentInfo::instance();
        std::ignore = info->known(url);
        QTRY_VERIFY_WITH_TIMEOUT(info->known(url).has_value(), 15000);
        QVERIFY(info->known(url)->icon.isEmpty());
        QVERIFY(info->known(url)->exists);
    }

    void atMostMaxKnown()
    {
        DocumentInfo *info = DocumentInfo::instance();
        for (int i = 0; i < DocumentInfo::kMaxKnown + 50; ++i) {
            std::ignore = info->known(file(QStringLiteral("none-%1.txt").arg(i)));
        }
        const QUrl last = file(QStringLiteral("none-%1.txt").arg(DocumentInfo::kMaxKnown + 49));
        QTRY_VERIFY_WITH_TIMEOUT(info->known(last).has_value(), 20000);
        QTest::qWait(500);
        QVERIFY(info->knownCount() <= DocumentInfo::kMaxKnown);
        QCOMPARE(info->known(last)->exists, false);
    }
};

QTEST_GUILESS_MAIN(TestDocumentInfo)

#include "test_documentinfo.moc"
