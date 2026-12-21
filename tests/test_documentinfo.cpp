/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    DocumentInfo learns what KIO says changed (KDirNotify) at once, for the
    files it touches - deleted, trashed, renamed, moved away, restored, a
    directory gone - and nothing else (#243); it keeps at most kMaxKnown
    files. The notifications go over the session bus: a private one only
    (run-with-activities.sh).
*/

#include "apps/documentinfo.h"
#include "apps/webicons.h"

#include <KDirNotify>

#include <QBuffer>
#include <QDataStream>
#include <QDir>
#include <QFile>
#include <QHash>
#include <QImage>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>

#include <tuple>

namespace
{
QByteArray pngOf(int side)
{
    QImage icon(side, side, QImage::Format_ARGB32);
    icon.fill(Qt::red);
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    icon.save(&buffer, "PNG");
    return bytes;
}

// A PNG of noise: large on disk, as an image a real one.
QByteArray noisyPng(int side)
{
    QImage image(side, side, QImage::Format_ARGB32);
    quint32 seed = 1;
    for (int y = 0; y < side; ++y) {
        for (int x = 0; x < side; ++x) {
            seed = seed * 1664525u + 1013904223u;
            image.setPixel(x, y, seed | 0xff000000u);
        }
    }
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return bytes;
}

// An .ico file of PNG frames of these sides.
QByteArray icoOf(const QList<int> &sides)
{
    QByteArray head;
    QByteArray body;
    QDataStream h(&head, QIODevice::WriteOnly);
    h.setByteOrder(QDataStream::LittleEndian);
    h << quint16(0) << quint16(1) << quint16(sides.size());
    quint32 offset = 6 + 16 * sides.size();
    for (const int side : sides) {
        const QByteArray frame = pngOf(side);
        h << quint8(side) << quint8(side) << quint8(0) << quint8(0) << quint16(1) << quint16(32) << quint32(frame.size()) << offset;
        offset += frame.size();
        body += frame;
    }
    return head + body;
}

// A web site on 127.0.0.1 with these files; any other path is a 404 page.
// It notes what it was asked for.
class LocalSite : public QObject
{
public:
    // @p raw: whole HTTP responses for some paths (a status other than 200).
    explicit LocalSite(const QHash<QByteArray, QByteArray> &files, const QHash<QByteArray, QByteArray> &raw = {})
        : m_files(files)
        , m_raw(raw)
    {
        m_server.listen(QHostAddress::LocalHost);
        connect(&m_server, &QTcpServer::newConnection, this, [this]() {
            QTcpSocket *socket = m_server.nextPendingConnection();
            connect(socket, &QTcpSocket::readyRead, socket, [this, socket]() {
                const QByteArray path = socket->readAll().split(' ').value(1);
                asked.append(QString::fromLatin1(path));
                if (m_raw.contains(path)) {
                    socket->write(m_raw.value(path));
                    socket->disconnectFromHost();
                    return;
                }
                const bool found = m_files.contains(path);
                const QByteArray body = found ? m_files.value(path) : QByteArray("<html>not here</html>");
                socket->write((found ? "HTTP/1.1 200 OK" : "HTTP/1.1 404 Not Found") + QByteArray("\r\nContent-Length: ") + QByteArray::number(body.size())
                              + "\r\nConnection: close\r\n\r\n" + body);
                socket->disconnectFromHost();
            });
        });
    }
    QUrl url(const QString &path) const
    {
        return QUrl(QStringLiteral("http://127.0.0.1:%1%2").arg(m_server.serverPort()).arg(path));
    }
    QStringList asked;

private:
    QTcpServer m_server;
    QHash<QByteArray, QByteArray> m_files;
    QHash<QByteArray, QByteArray> m_raw;
};
}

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

    // The side of the icon @p url learns, once it has.
    static int iconSideOf(const QUrl &url)
    {
        DocumentInfo *info = DocumentInfo::instance();
        std::ignore = info->known(url);
        if (!QTest::qWaitFor(
                [&] {
                    return info->known(url).has_value();
                },
                15000)) {
            return -1;
        }
        return QImage(info->known(url)->icon).width();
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

    // known() runs inside the favourites' filter and the grids' data():
    // what it learns is said later, never while it is asked - a change
    // said then made the favourites refilter inside their own filter, and
    // a web link showed twice, or not at all (#243, after a restart).
    void whatIsLearntIsNeverSaidWhileAsked()
    {
        DocumentInfo *info = DocumentInfo::instance();
        info->setWebIconsEnabled(false); // learnt without a request: at once
        QSignalSpy changed(info, &DocumentInfo::changed);
        const QUrl url(QStringLiteral("https://example.invalid/said-later"));
        std::ignore = info->known(url);
        QCOMPARE(changed.count(), 0);
        QTRY_COMPARE(changed.count(), 1);
    }

    // Off - the default - a web link asks its site for nothing and shows the
    // browser icon; switched on, the web links known learn their icon.
    void webIconsAreOptIn()
    {
        DocumentInfo *info = DocumentInfo::instance();
        info->setWebIconsEnabled(false);
        LocalSite site({{"/apple-touch-icon.png", pngOf(180)}});
        const QUrl url = site.url(QStringLiteral("/"));
        std::ignore = info->known(url);
        QTRY_VERIFY(info->known(url).has_value());
        QVERIFY(info->known(url)->icon.isEmpty());
        QTest::qWait(500);
        QVERIFY(site.asked.isEmpty());
        info->setWebIconsEnabled(true);
        QTRY_VERIFY_WITH_TIMEOUT(!info->known(url)->icon.isEmpty(), 15000);
        QCOMPARE(site.asked, QStringList{QStringLiteral("/apple-touch-icon.png")});
        info->setWebIconsEnabled(false);
        QTRY_VERIFY(info->known(url)->icon.isEmpty());
    }

    // Web icons switched off while a fetch is on its way: what it brings
    // is not shown (review 2026-12-18).
    void anIconFetchedAfterSwitchingOffIsDropped()
    {
        DocumentInfo *info = DocumentInfo::instance();
        info->setWebIconsEnabled(true);
        LocalSite site({{"/apple-touch-icon.png", pngOf(64)}});
        const QUrl url = site.url(QStringLiteral("/late"));
        std::ignore = info->known(url); // the fetch starts
        info->setWebIconsEnabled(false); // before it is back
        QTRY_VERIFY_WITH_TIMEOUT(info->known(url).has_value(), 15000);
        QTest::qWait(500);
        QVERIFY(info->known(url)->icon.isEmpty());
    }

    // A web link (#243) learns its icon as large as the site offers it -
    // the touch icon first - and asks the site for nothing else: the page
    // itself is never fetched or stat'ed.
    void aWebLinkLearnsItsTouchIcon()
    {
        DocumentInfo::instance()->setWebIconsEnabled(true);
        LocalSite site({{"/apple-touch-icon.png", pngOf(180)}, {"/favicon.ico", pngOf(16)}});
        const QUrl url = site.url(QStringLiteral("/some/page"));
        QCOMPARE(iconSideOf(url), 180);
        QCOMPARE(site.asked, QStringList{QStringLiteral("/apple-touch-icon.png")});
    }

    // No touch icon: the favicon's largest frame, not its 16x16.
    void elseTheLargestFaviconFrame()
    {
        DocumentInfo::instance()->setWebIconsEnabled(true);
        LocalSite site({{"/favicon.ico", icoOf({16, 48, 32})}});
        QCOMPARE(iconSideOf(site.url(QStringLiteral("/"))), 48);
        QCOMPARE(site.asked, (QStringList{QStringLiteral("/apple-touch-icon.png"), QStringLiteral("/favicon.ico")}));
    }

    // An icon file larger than an icon is refused, unread; a site with
    // none is not asked again this session.
    void tooLargeIsRefusedAndNoneIsNotAskedAgain()
    {
        DocumentInfo::instance()->setWebIconsEnabled(true);
        const QByteArray big = noisyPng(600);
        QVERIFY(big.size() > WebIcons::kMaxBytes); // a valid image, only too large
        LocalSite site({{"/apple-touch-icon.png", big}});
        const QUrl url = site.url(QStringLiteral("/"));
        DocumentInfo *info = DocumentInfo::instance();
        std::ignore = info->known(url);
        QTRY_VERIFY_WITH_TIMEOUT(info->known(url).has_value(), 15000);
        QVERIFY(info->known(url)->icon.isEmpty());
        const QStringList asked = site.asked;
        info->revalidate({url});
        std::ignore = info->known(site.url(QStringLiteral("/other")));
        QTest::qWait(1000);
        QCOMPARE(site.asked, asked);
    }

    // An error page is no icon, even when its body is an image; a redirect
    // leads to http(s) only - not to data:, file: or a handler's scheme
    // (review 2026-12-18: KIO's own favicon job does not either).
    void errorPagesAndOtherSchemesAreNoIcon()
    {
        DocumentInfo::instance()->setWebIconsEnabled(true);
        const QByteArray image = pngOf(64);
        const QByteArray notFound = "HTTP/1.1 404 Not Found\r\nContent-Type: image/png\r\nContent-Length: " + QByteArray::number(image.size())
            + "\r\nConnection: close\r\n\r\n" + image;
        const QByteArray toData =
            "HTTP/1.1 302 Found\r\nLocation: data:image/png;base64," + image.toBase64() + "\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
        LocalSite site({}, {{"/apple-touch-icon.png", toData}, {"/favicon.ico", notFound}});
        const QUrl url = site.url(QStringLiteral("/"));
        DocumentInfo *info = DocumentInfo::instance();
        std::ignore = info->known(url);
        QTRY_VERIFY_WITH_TIMEOUT(info->known(url).has_value(), 15000);
        QVERIFY(info->known(url)->icon.isEmpty());
    }

    // A site that cannot be reached: known, with no icon - the view's
    // fallback - and no error beyond that.
    void anUnreachableSiteHasNoFavicon()
    {
        DocumentInfo::instance()->setWebIconsEnabled(true);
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

    // revalidate() asks again about the files it is given - the file
    // favourites - not every file ever resolved (review 2026-12-18).
    void revalidateAsksOnlyTheFilesGiven()
    {
        const QUrl a = file(QStringLiteral("a.txt"));
        const QUrl b = file(QStringLiteral("b.txt"));
        QVERIFY(write(a) && write(b));
        learn(a);
        learn(b);
        QVERIFY(QFile::remove(a.toLocalFile()));
        QVERIFY(QFile::remove(b.toLocalFile()));
        DocumentInfo::instance()->revalidate({a});
        QTRY_VERIFY(!exists(a));
        QTest::qWait(300);
        QVERIFY(exists(b)); // not asked
    }

    // An error that says nothing of the file (here a scheme KIO does not
    // know) is remembered as asked: it was not, and each read of the
    // favourite started another job (review 2026-12-21, A2).
    void anErrorIsNotAskedAgainAtOnce()
    {
        DocumentInfo *info = DocumentInfo::instance();
        const QUrl url(QStringLiteral("nosuchscheme://host/file"));
        const int before = info->knownCount();
        QVERIFY(!info->known(url));
        QTRY_COMPARE(info->knownCount(), before + 1);
        QTRY_VERIFY(!info->isPending(url));
        // Still nothing to say of it - and not asked again for it.
        (void)info->known(url);
        QVERIFY(!info->isPending(url));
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
