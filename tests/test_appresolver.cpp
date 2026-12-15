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

#include "appresolver.h"
#include "defaultappsresolver.h"
#include "documentinfo.h"
#include "iconname.h"

#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QThread>

#include <sys/stat.h>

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

    void aFifoDoesNotBlock()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("pipe"));
        QCOMPARE(::mkfifo(QFile::encodeName(path).constData(), 0600), 0);
        QThread *resolving = QThread::create([path]() {
            (void)AppResolver::resolve(path); // only whether it returns
        });
        resolving->start();
        const bool returned = resolving->wait(2000);
        if (!returned) {
            // Let the blocked open() go, so the test can end.
            QFile writer(path);
            QVERIFY(writer.open(QIODevice::WriteOnly));
            resolving->wait();
        }
        delete resolving;
        QVERIFY2(returned, "resolving a FIFO favourite blocked");
    }
};

QTEST_GUILESS_MAIN(TestAppResolver)
#include "test_appresolver.moc"
