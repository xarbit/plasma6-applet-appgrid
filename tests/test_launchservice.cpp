/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    AppResolver and LaunchService: the parts that need no running desktop —
    resolving documents and unknown ids, the key a launch is recorded under,
    and refusing what resolves to nothing (no launch, nothing recorded).
*/

#include "appresolver.h"
#include "launchservice.h"

#include <KService>
#include <QFile>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

class TestLaunchService : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    // The ids resolve through KSycoca: a throwaway one, not the user's
    // (review 2026-12-15, C3-OP).
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
    }

    // A launch counts under the app that started, as KService names it - not
    // under the id it was asked for: a favourite "preferred://browser" was
    // counted, listed in the recents and reported to the activities under the
    // role, the browser's own count never moved (review 2026-12-15, C1-SO).
    void theKeyIsTheAppThatStarted()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("appgrid-test-key.desktop"));
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(
            "[Desktop Entry]\nType=Application\nName=Key\nExec=true\nActions=newWindow;\n\n"
            "[Desktop Action newWindow]\nName=New Window\nExec=true\n");
        file.close();
        const KService::Ptr service(new KService(path));
        QVERIFY(service->isValid());

        AppResolver::Target app;
        app.service = service;
        QCOMPARE(LaunchService::launchKey(app), service->storageId());
        // An action counts as itself; one that is gone left no action in the
        // target, and the app is what started.
        AppResolver::Target action = app;
        action.action = service->actions().constFirst();
        QCOMPARE(LaunchService::launchKey(action), service->storageId() + QStringLiteral("?action=newWindow"));
    }

    // A document is no app: nothing is counted.
    void aDocumentCountsNothing()
    {
        AppResolver::Target document;
        document.documentUrl = QUrl::fromLocalFile(QStringLiteral("/home/user/notes.txt"));
        QVERIFY(LaunchService::launchKey(document).isEmpty());
        QVERIFY(LaunchService::launchKey(AppResolver::Target{}).isEmpty());
    }

    void resolvesExistingDocument()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("notes.txt"));
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("hello\n");
        file.close();

        const AppResolver::Target target = AppResolver::resolve(path);
        QVERIFY(target.isValid());
        QVERIFY(!target.service);
        QCOMPARE(target.documentUrl, QUrl::fromLocalFile(path));
        QCOMPARE(target.name, QStringLiteral("notes.txt"));
        QCOMPARE(target.icon, QStringLiteral("text-plain"));
        QVERIFY(AppResolver::resolve(QUrl::fromLocalFile(path).toString()).isValid());
    }

    void missingDocumentAndUnknownAppDoNotResolve()
    {
        QVERIFY(!AppResolver::resolve(QString()).isValid());
        // A missing document is dropped once KIO, off the GUI thread, says so
        // (DocumentInfo); the resolver itself never touches the file.
        QTRY_VERIFY(!AppResolver::resolve(QStringLiteral("/nonexistent/appgrid-test/notes.txt")).isValid());
        QVERIFY(!AppResolver::resolve(QStringLiteral("appgrid-test-nonexistent.desktop")).isValid());
        QVERIFY(!AppResolver::resolve(QStringLiteral("applications:appgrid-test-nonexistent.desktop?action=x")).isValid());
        QVERIFY(AppResolver::actions(KService::Ptr()).isEmpty());
        QVERIFY(AppResolver::actionData(QStringLiteral("appgrid-test-nonexistent.desktop?action=x")).isEmpty());
        QVERIFY(AppResolver::actionData(QStringLiteral("/nonexistent/appgrid-test/notes.txt")).isEmpty());
    }

    void unresolvableLaunchRecordsNothing()
    {
        LaunchService service;
        QSignalSpy launched(&service, &LaunchService::appLaunched);
        QVERIFY(!service.launch(QString()));
        QVERIFY(!service.launch(QStringLiteral("appgrid-test-nonexistent.desktop")));
        QTRY_VERIFY(!AppResolver::resolve(QStringLiteral("/nonexistent/appgrid-test/notes.txt")).isValid());
        QVERIFY(!service.launch(QStringLiteral("/nonexistent/appgrid-test/notes.txt")));
        QVERIFY(!service.launchAction(QStringLiteral("appgrid-test-nonexistent.desktop"), QStringLiteral("x")));
        QVERIFY(!service.launchAction(QString(), QStringLiteral("x")));
        QCOMPARE(launched.count(), 0);
        QVERIFY(service.appActions(QStringLiteral("appgrid-test-nonexistent.desktop")).isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestLaunchService)

#include "test_launchservice.moc"
