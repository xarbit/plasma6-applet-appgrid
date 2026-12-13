/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    AppResolver for a document favourite, which runs on the GUI thread in
    every model's data(): a name Qt can place decides the type without
    reading the file, and a FIFO (which Qt types by stat, as inode/fifo)
    does not block. Review 2026-12-13 A1-DS feared both; this pins that
    neither happens. (A name without a known extension is still sniffed, and
    the stat for a deleted file stays: see the review's findings.)
*/

#include "appresolver.h"
#include "defaultappsresolver.h"

#include <QFile>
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
