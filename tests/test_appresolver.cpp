/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    AppResolver, which runs on the GUI thread in every model's data() and
    the favourites' filter. A document favourite resolves without touching
    the file: by its name at once, then by what KIO learns off the thread
    (DocumentInfo) - a stat() there blocked on a dead network mount (review
    2026-12-13, A1-DS). preferred://<role> names the role's default app
    (A2-DS).
*/

#include "apps/appresolver.h"
#include "apps/defaultappsresolver.h"
#include "apps/documentinfo.h"
#include "common/iconname.h"
#include "favorites/appgridfavoritesmodel.h"
#include "favorites/favoritekey.h"
#include "system/launchservice.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QThread>

#include <atomic>
#include <tuple>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

class TestAppResolver : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void aDocumentResolvesByItsName()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("notes.txt"));
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("%PDF-1.4"); // content that says otherwise: the name decides
        file.close();
        const AppResolver::Target target = AppResolver::resolve(path);
        QVERIFY(target.isValid());
        QCOMPARE(target.name, QStringLiteral("notes.txt"));
        QCOMPARE(target.icon, QStringLiteral("text-plain"));
    }

    // preferred://<role> (Kickoff's default favourites) names the role's
    // default app; an unknown role, or one with no default set, is nothing
    // (review 2026-12-13, A2-DS).
    void aPreferredRoleNamesItsDefault()
    {
        QCOMPARE(DefaultAppsResolver::mimeTypeForRole(QStringLiteral("browser")), QStringLiteral("x-scheme-handler/https"));
        QCOMPARE(DefaultAppsResolver::mimeTypeForRole(QStringLiteral("mail")), QStringLiteral("x-scheme-handler/mailto"));
        QCOMPARE(DefaultAppsResolver::mimeTypeForRole(QStringLiteral("filemanager")), QStringLiteral("inode/directory"));
        QVERIFY(DefaultAppsResolver::mimeTypeForRole(QStringLiteral("nonsense")).isEmpty());
        QVERIFY(!AppResolver::resolve(QStringLiteral("preferred://nonsense")).isValid());
        // Whatever this machine's browser is, the favourite resolves to it.
        const QString browser = DefaultAppsResolver::roleDefault(QStringLiteral("browser"));
        const AppResolver::Target target = AppResolver::resolve(QStringLiteral("preferred://browser"));
        QCOMPARE(target.isValid(), !browser.isEmpty());
        if (target.service) {
            QCOMPARE(target.service->storageId(), browser);
        }
    }

    // The app an id stands for, for what only an app has (Discover): never a
    // document - KService made a "service" of any existing file, so a PDF
    // favourite offered "Manage in Discover" (QA 2026-12-15, QA16) -, the
    // role's default for preferred://, the app of a jump-list action.
    void serviceOfIsAnAppOrNothing()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("paper.pdf"));
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("%PDF-1.4");
        file.close();
        QVERIFY(!AppResolver::serviceOf(path));
        QVERIFY(!AppResolver::serviceOf(QUrl::fromLocalFile(path).toString()));
        QVERIFY(!AppResolver::serviceOf(QString()));
        QVERIFY(!AppResolver::serviceOf(QStringLiteral("preferred://nonsense")));
        const QString browser = DefaultAppsResolver::roleDefault(QStringLiteral("browser"));
        if (browser.isEmpty()) {
            QSKIP("no default browser here");
        }
        QCOMPARE(AppResolver::serviceOf(QStringLiteral("preferred://browser"))->storageId(), browser);
        QCOMPARE(AppResolver::serviceOf(browser + QStringLiteral("?action=new-window"))->storageId(), browser);
        QCOMPARE(AppResolver::serviceOf(QStringLiteral("applications:") + browser)->storageId(), browser);
    }

    // A .desktop file dropped from outside the applications directories
    // (#243): until KDE trusts it - executable, as the user marks it - its
    // own name and icon are not shown (it could call itself "Firefox"); it
    // runs as an application all the same, through KIO, which asks.
    static QString writeDesktop(const QString &path, const QByteArray &body, bool executable)
    {
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly) || f.write(body) != body.size()) {
            return {};
        }
        f.close();
        if (executable) {
            f.setPermissions(f.permissions() | QFileDevice::ExeOwner);
        } else if (::geteuid() == 0 && ::chown(QFile::encodeName(path).constData(), 65534, 65534) != 0) {
            // KDE trusts a file root owns (KDesktopFile::
            // isAuthorizedDesktopFile): as root - CI's container - an
            // untrusted one is nobody's.
            return {};
        }
        return path;
    }
    void anUntrustedDesktopFileShowsAsAFile()
    {
        QTemporaryDir dir;
        const QString path =
            writeDesktop(dir.filePath(QStringLiteral("firefox.desktop")), "[Desktop Entry]\nType=Application\nName=Firefox\nIcon=firefox\nExec=true\n", false);
        QVERIFY(!path.isEmpty());
        std::ignore = AppResolver::resolve(path);
        QTRY_VERIFY(AppResolver::resolve(path).desktopApplication);
        const AppResolver::Target target = AppResolver::resolve(path);
        QCOMPARE(target.name, QStringLiteral("firefox.desktop"));
        QCOMPARE(target.icon, QStringLiteral("application-x-desktop"));
    }
    void aTrustedDesktopFileShowsItsOwnNameAndIcon()
    {
        QTemporaryDir dir;
        const QString path = writeDesktop(dir.filePath(QStringLiteral("tool.desktop")),
                                          "[Desktop Entry]\nType=Application\nName=My Tool\nIcon=utilities-terminal\nExec=true\n",
                                          true);
        QVERIFY(!path.isEmpty());
        std::ignore = AppResolver::resolve(path);
        QTRY_COMPARE(AppResolver::resolve(path).name, QStringLiteral("My Tool"));
        QCOMPARE(AppResolver::resolve(path).icon, QStringLiteral("utilities-terminal"));
        QVERIFY(AppResolver::resolve(path).desktopApplication);
    }
    // Trusted or not, an Icon= that is a web address is not fetched: the
    // file's kind shows, as for an app's (review 2026-12-22, A3).
    void aDesktopFilesWebIconIsNotFetched()
    {
        QTemporaryDir dir;
        const QString path = writeDesktop(dir.filePath(QStringLiteral("web.desktop")),
                                          "[Desktop Entry]\nType=Application\nName=Web Tool\nIcon=http://127.0.0.1:1/x.png\nExec=true\n",
                                          true);
        QVERIFY(!path.isEmpty());
        std::ignore = AppResolver::resolve(path);
        QTRY_COMPARE(AppResolver::resolve(path).name, QStringLiteral("Web Tool"));
        QCOMPARE(AppResolver::resolve(path).icon, QStringLiteral("application-x-desktop"));
    }
    // A Type=Link file opens its URL only when KDE trusts it: an untrusted
    // one could send any scheme (steam://, zoommtg://) to its handler,
    // unseen - the user sees "x.desktop", never the target - and any
    // process can link one as a favourite (review 2026-12-18). Untrusted,
    // the file opens as text.
    void aLinkDesktopFileOpensItsUrlOnlyWhenTrusted()
    {
        QTemporaryDir dir;
        const QByteArray body = "[Desktop Entry]\nType=Link\nName=Site\nURL=zoommtg://example.org/join\n";
        const QString untrusted = writeDesktop(dir.filePath(QStringLiteral("site.desktop")), body, false);
        const QString trusted = writeDesktop(dir.filePath(QStringLiteral("mine.desktop")), body, true);
        QVERIFY(!untrusted.isEmpty() && !trusted.isEmpty());
        std::ignore = AppResolver::resolve(untrusted);
        QTRY_COMPARE(AppResolver::resolve(trusted).desktopLink, QUrl(QStringLiteral("zoommtg://example.org/join")));
        QCOMPARE(LaunchService::howToStart(AppResolver::resolve(trusted)), LaunchService::How::OpenLink);
        QTRY_COMPARE(AppResolver::resolve(untrusted).icon, QStringLiteral("application-x-desktop")); // learnt
        QVERIFY(!AppResolver::resolve(untrusted).desktopLink.isValid());
        QCOMPARE(LaunchService::howToStart(AppResolver::resolve(untrusted)), LaunchService::How::OpenAsText);
        QVERIFY(!AppResolver::resolve(untrusted).desktopApplication);
        QCOMPARE(AppResolver::resolve(untrusted).name, QStringLiteral("site.desktop"));
    }

    // The same file as Kickoff favourites it - an app by its path,
    // "applications:/…/x.desktop" (#243): the same rule. Untrusted - and
    // until KDE's answer is known - its file name and the generic icon;
    // trusted, its own.
    void anAppByPathShowsItsNameOnlyWhenTrusted()
    {
        QTemporaryDir dir;
        const QString untrusted =
            writeDesktop(dir.filePath(QStringLiteral("firefox.desktop")), "[Desktop Entry]\nType=Application\nName=Firefox\nIcon=firefox\nExec=true\n", false);
        const QString trusted = writeDesktop(dir.filePath(QStringLiteral("tool.desktop")),
                                             "[Desktop Entry]\nType=Application\nName=My Tool\nIcon=utilities-terminal\nExec=true\n",
                                             true);
        QVERIFY(!untrusted.isEmpty() && !trusted.isEmpty());
        const QString untrustedId = QStringLiteral("applications:") + untrusted;
        const QString trustedId = QStringLiteral("applications:") + trusted;
        const AppResolver::Target first = AppResolver::resolve(untrustedId);
        QVERIFY(first.isValid());
        QCOMPARE(first.name, QStringLiteral("firefox.desktop")); // not known yet: untrusted
        QCOMPARE(first.icon, QStringLiteral("application-x-desktop"));
        QTRY_COMPARE(AppResolver::resolve(trustedId).name, QStringLiteral("My Tool"));
        QCOMPARE(AppResolver::resolve(trustedId).icon, QStringLiteral("utilities-terminal"));
        QCOMPARE(LaunchService::howToStart(AppResolver::resolve(trustedId)), LaunchService::How::RunDesktopFile);
        QTRY_VERIFY(AppResolver::resolve(untrustedId).desktopApplication); // learnt
        QCOMPARE(AppResolver::resolve(untrustedId).name, QStringLiteral("firefox.desktop"));
        QCOMPARE(AppResolver::resolve(untrustedId).icon, QStringLiteral("application-x-desktop"));
        // Run through KIO all the same, which asks: never bypassed.
        QCOMPARE(LaunchService::howToStart(AppResolver::resolve(untrustedId)), LaunchService::How::RunDesktopFile);
    }

    // A Type=Link file linked as Kickoff links any .desktop file - an app
    // by its path - is no application: the file, which opens its URL.
    void aLinkByPathOpensItsUrl()
    {
        QTemporaryDir dir;
        const QString path =
            writeDesktop(dir.filePath(QStringLiteral("site.desktop")), "[Desktop Entry]\nType=Link\nName=Site\nURL=https://example.org/\n", true);
        QVERIFY(!path.isEmpty());
        const QString id = QStringLiteral("applications:") + path;
        QVERIFY(!AppResolver::resolve(id).service);
        QTRY_COMPARE(AppResolver::resolve(id).desktopLink, QUrl(QStringLiteral("https://example.org/")));
        QCOMPARE(LaunchService::howToStart(AppResolver::resolve(id)), LaunchService::How::OpenLink);
    }

    // A web link (#243): host and path, without the scheme, "www." or a
    // trailing slash; a browser icon until its favicon is known. (A port
    // nothing listens on: no request leaves the machine.)
    void aWebLinkShowsHostAndPath()
    {
        const AppResolver::Target target = AppResolver::resolve(QStringLiteral("http://www.localhost:1/news/"));
        QVERIFY(target.isValid());
        QCOMPARE(target.name, QStringLiteral("localhost/news"));
        QCOMPARE(target.icon, QStringLiteral("internet-web-browser"));
        QCOMPARE(LaunchService::howToStart(target), LaunchService::How::OpenDocument);
    }

    // A file KIO finds gone is a dead favourite: shown by its name until
    // KIO answers, then dropped - with no stat() of its own.
    void aGoneFileDropsOnceKioAnswers()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("never-there.odt"));
        const AppResolver::Target first = AppResolver::resolve(path);
        QVERIFY(first.isValid()); // not known yet: shown, typed by its name
        QCOMPARE(first.icon, QStringLiteral("application-vnd.oasis.opendocument.text"));
        QTRY_VERIFY(!AppResolver::resolve(path).isValid());
    }

    // A file deleted (or moved to the trash) after it was learnt: nothing
    // reads it again on its own - the favourites' filter and the grids'
    // cached fields do not - so it stayed shown (#243). revalidate() asks
    // KIO again for the files given; the answer drops it, and a file back
    // from the trash returns.
    void aFileDeletedLaterDropsOnRevalidate()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("later-gone.txt"));
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.close();
        QSignalSpy changed(DocumentInfo::instance(), &DocumentInfo::changed);
        QVERIFY(AppResolver::resolve(path).isValid());
        QTRY_VERIFY(changed.count() >= 1);
        QVERIFY(AppResolver::resolve(path).isValid());
        QVERIFY(QFile::remove(path));
        changed.clear();
        DocumentInfo::instance()->revalidate({QUrl::fromLocalFile(path)});
        QTRY_VERIFY(changed.count() >= 1);
        QVERIFY(!AppResolver::resolve(path).isValid());
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.close();
        changed.clear();
        DocumentInfo::instance()->revalidate({QUrl::fromLocalFile(path)});
        QTRY_VERIFY(changed.count() >= 1);
        QVERIFY(AppResolver::resolve(path).isValid());
    }

    // What KIO learns replaces the guess by name: a folder has no extension.
    void aFolderGetsItsIconFromKio()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("Projects"));
        QVERIFY(QDir().mkpath(path));
        QSignalSpy changed(DocumentInfo::instance(), &DocumentInfo::changed);
        QCOMPARE(AppResolver::resolve(path).icon, QStringLiteral("unknown"));
        QTRY_VERIFY(changed.count() >= 1);
        QCOMPARE(AppResolver::resolve(path).icon, QStringLiteral("inode-directory"));
    }

    // An icon is a name or a local path; a URL is dropped for the fallback,
    // never fetched (review 2026-12-13, F21-MI).
    void anIconUrlIsDropped()
    {
        QCOMPARE(IconName::safe(QStringLiteral("org.kde.kate")), QStringLiteral("org.kde.kate"));
        QCOMPARE(IconName::safe(QStringLiteral("/usr/share/pixmaps/x.png")), QStringLiteral("/usr/share/pixmaps/x.png"));
        QCOMPARE(IconName::safe(QStringLiteral("file:///usr/share/pixmaps/x.png")), QStringLiteral("file:///usr/share/pixmaps/x.png"));
        QVERIFY(IconName::safe(QStringLiteral("http://example.org/x.png")).isEmpty());
        QVERIFY(IconName::safe(QStringLiteral("https://example.org/x.png")).isEmpty());
        QVERIFY(IconName::safe(QStringLiteral("ftp://example.org/x.png")).isEmpty());
    }

    // The theme's icon files as the names a chooser lists: each once,
    // sorted, the extension and the folder gone.
    void iconNamesFromTheThemesFiles()
    {
        QCOMPARE(IconName::fromPaths({QStringLiteral("/usr/share/icons/breeze/apps/48/kate.svg"),
                                      QStringLiteral("/usr/share/icons/hicolor/32x32/apps/kate.png"),
                                      QStringLiteral("/usr/share/icons/breeze/places/32/folder.svg"),
                                      QStringLiteral("/usr/share/icons/hicolor/32x32/apps/org.kde.dolphin.png"),
                                      QString()}),
                 (QStringList{QStringLiteral("folder"), QStringLiteral("kate"), QStringLiteral("org.kde.dolphin")}));
    }

    // Resolved on the GUI thread, where the resolver and its KIO lookups
    // live: it ran in a worker thread, which made the document cache's
    // singleton and its jobs there (review 2026-12-15, A9-SO). A watchdog
    // thread lets a blocked open() go after 2 s, so a hang fails instead of
    // stopping the run.
    // An app by the path of its .desktop file (Kickoff's spelling): keying
    // it and resolving it read nothing on this thread - KService made from
    // the path parsed the file in every row's data() and every key, and
    // a dead mount hung the launcher (review 2026-12-18). A FIFO stands in
    // for the dead mount; DocumentInfo reads the file off this thread.
    void anAppByPathIsNotReadHere()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("stuck.desktop"));
        QCOMPARE(::mkfifo(QFile::encodeName(path).constData(), 0600), 0);
        const QString id = QStringLiteral("applications:") + path;
        QElapsedTimer timer;
        timer.start();
        std::atomic_bool done = false;
        QThread *watchdog = QThread::create([path, &done]() {
            for (int i = 0; i < 20 && !done; ++i) {
                QThread::msleep(100);
            }
            if (!done) {
                const int fd = ::open(QFile::encodeName(path).constData(), O_WRONLY | O_NONBLOCK);
                if (fd >= 0) {
                    ::close(fd);
                }
            }
        });
        watchdog->start();
        const FavoriteKeys keys(&AppGridFavoritesModel::menuIdOf);
        QCOMPARE(keys.of(id).stored(), id);
        (void)AppResolver::resolve(id);
        const qint64 took = timer.elapsed();
        done = true;
        watchdog->wait();
        delete watchdog;
        QVERIFY2(took < 1500, "keying or resolving an app by path read the file here");
        // Free the reader DocumentInfo started off this thread: a writer
        // that closes at once gives it end of file.
        for (int i = 0; i < 50; ++i) {
            const int fd = ::open(QFile::encodeName(path).constData(), O_WRONLY | O_NONBLOCK);
            if (fd >= 0) {
                ::close(fd);
                break;
            }
            QTest::qWait(20);
        }
    }

    void aFifoDoesNotBlock()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("pipe"));
        QCOMPARE(::mkfifo(QFile::encodeName(path).constData(), 0600), 0);
        std::atomic_bool done = false;
        QThread *watchdog = QThread::create([path, &done]() {
            for (int i = 0; i < 20 && !done; ++i) {
                QThread::msleep(100);
            }
            if (!done) {
                // O_NONBLOCK: no reader left, the open fails rather than wait.
                const int fd = ::open(QFile::encodeName(path).constData(), O_WRONLY | O_NONBLOCK);
                if (fd >= 0) {
                    ::close(fd);
                }
            }
        });
        watchdog->start();
        QElapsedTimer timer;
        timer.start();
        (void)AppResolver::resolve(path); // only whether it returns
        const qint64 took = timer.elapsed();
        done = true;
        watchdog->wait();
        delete watchdog;
        QVERIFY2(took < 1500, "resolving a FIFO favourite blocked");
    }
};

QTEST_GUILESS_MAIN(TestAppResolver)
#include "test_appresolver.moc"
