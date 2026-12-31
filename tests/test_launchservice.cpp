/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    AppResolver and LaunchService: the parts that need no running desktop —
    resolving documents and unknown ids, the key a launch is recorded under,
    and refusing what resolves to nothing (no launch, nothing recorded).
*/

#include "apps/appresolver.h"
#include "system/launchservice.h"

#include <KApplicationTrader>
#include <KIO/ApplicationLauncherJob>
#include <KService>
#include <KSycoca>
#include <QDir>
#include <QFile>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

#include <unistd.h>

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
    // How a target starts (#243): a .desktop document runs only as an
    // application KIO checks - trusted or not, KIO decides and asks - a
    // link opens its URL, anything else opens as a file; nothing is run
    // another way.
    void howEachTargetStarts()
    {
        AppResolver::Target doc;
        doc.documentUrl = QUrl::fromLocalFile(QStringLiteral("/home/u/notes.txt"));
        QCOMPARE(LaunchService::howToStart(doc), LaunchService::How::OpenDocument);
        AppResolver::Target app = doc;
        app.documentUrl = QUrl::fromLocalFile(QStringLiteral("/home/u/tool.desktop"));
        app.desktopApplication = true;
        QCOMPARE(LaunchService::howToStart(app), LaunchService::How::RunDesktopFile);
        AppResolver::Target remote = app;
        remote.documentUrl = QUrl(QStringLiteral("smb://host/tool.desktop"));
        QCOMPARE(LaunchService::howToStart(remote), LaunchService::How::OpenAsText); // never run remote
        // A .desktop file neither run nor followed - an untrusted link -
        // opens as text: KIO's OpenUrlJob follows a Type=Link file's URL
        // whatever its options (review 2026-12-18).
        AppResolver::Target untrustedLink = doc;
        untrustedLink.documentUrl = QUrl::fromLocalFile(QStringLiteral("/home/u/site.desktop"));
        QCOMPARE(LaunchService::howToStart(untrustedLink), LaunchService::How::OpenAsText);
        AppResolver::Target link = doc;
        link.documentUrl = QUrl::fromLocalFile(QStringLiteral("/home/u/site.desktop"));
        link.desktopLink = QUrl(QStringLiteral("https://example.org/"));
        QCOMPARE(LaunchService::howToStart(link), LaunchService::How::OpenLink);
        // An installed app starts as itself, or as the action asked for -
        // whatever document the target also names.
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QFile file(dir.filePath(QStringLiteral("appgrid-test-how.desktop")));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(
            "[Desktop Entry]\nType=Application\nName=How\nExec=true\nActions=newWindow;\n\n"
            "[Desktop Action newWindow]\nName=New Window\nExec=true\n");
        file.close();
        AppResolver::Target installed = app;
        installed.service = KService::Ptr(new KService(file.fileName()));
        QVERIFY(installed.service->isValid());
        QCOMPARE(LaunchService::howToStart(installed), LaunchService::How::Service);
        installed.action = installed.service->actions().constFirst();
        QCOMPARE(LaunchService::howToStart(installed), LaunchService::How::Action);
    }

    // KIO's own check, held here in case KIO ever changes it: an
    // application .desktop file KDE does not trust, with no UI delegate to
    // ask the user, is not run - an error, and nothing happens. (AppGrid's
    // runDesktopFile attaches KDE's default delegate, which asks instead:
    // that dialog is not testable here.)
    void kdeRunsNoUntrustedDesktopFileUnasked()
    {
        QTemporaryDir dir;
        const QString marker = dir.filePath(QStringLiteral("ran"));
        const QString path = dir.filePath(QStringLiteral("evil.desktop"));
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("[Desktop Entry]\nType=Application\nName=Evil\nExec=touch " + marker.toUtf8() + "\n");
        f.close();
        // KDE trusts a file root owns: as root (CI's container) it is
        // nobody's, as an untrusted file is.
        if (::geteuid() == 0) {
            QCOMPARE(::chown(QFile::encodeName(path).constData(), 65534, 65534), 0);
        }
        auto *job = new KIO::ApplicationLauncherJob(KService::Ptr(new KService(path)));
        QVERIFY(!job->exec());
        QVERIFY(job->error() != 0);
        QTest::qWait(500);
        QVERIFY(!QFile::exists(marker));
    }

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

    // What a launch does, with the start itself recorded instead of run: the
    // app's key goes to the starter, which tells KActivities under it (the
    // recents and Most Used, #242); an action under its own key; a document
    // starts; what resolves to nothing starts nothing (review 2026-12-15,
    // C5-SO).
    void aLaunchStartsUnderTheAppsKey()
    {
        const QString applications = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/applications");
        QVERIFY(QDir().mkpath(applications));
        const QString id = QStringLiteral("appgrid-test-launch.desktop");
        QFile file(applications + QLatin1Char('/') + id);
        // Gone however the test ends: the test-mode menu is shared.
        const auto removeIt = qScopeGuard([&file] {
            QFile::remove(file.fileName());
        });
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write(
            "[Desktop Entry]\nType=Application\nName=Launch\nExec=true\nActions=newWindow;\n\n"
            "[Desktop Action newWindow]\nName=New Window\nExec=true\n");
        file.close();
        KSycoca::self()->ensureCacheValid();
        QVERIFY(KService::serviceByStorageId(id));

        QStringList events;
        LaunchService service([&events](const AppResolver::Target &target, const QString &key) {
            events << (target.service ? QString(QStringLiteral("start ") + key) : QString(QStringLiteral("open ") + target.documentUrl.fileName()));
        });

        QVERIFY(service.launch(id));
        QVERIFY(service.launch(id + QStringLiteral("?action=newWindow")));
        QTemporaryDir dir;
        const QString document = dir.filePath(QStringLiteral("notes.txt"));
        QFile notes(document);
        QVERIFY(notes.open(QIODevice::WriteOnly));
        notes.close();
        QVERIFY(service.launch(document));
        QVERIFY(!service.launch(QStringLiteral("appgrid-test-nonexistent.desktop")));

        const QString action = id + QStringLiteral("?action=newWindow");
        QCOMPARE(events, QStringList({QStringLiteral("start ") + id, QStringLiteral("start ") + action, QStringLiteral("open notes.txt")}));

        // The jump list the menu offers, and starting one of it by name.
        const QVariantList actions = service.appActions(id);
        QCOMPARE(actions.size(), 1);
        QCOMPARE(actions.constFirst().toMap().value(QStringLiteral("name")).toString(), QStringLiteral("newWindow"));
        QCOMPARE(actions.constFirst().toMap().value(QStringLiteral("text")).toString(), QStringLiteral("New Window"));
        events.clear();
        QVERIFY(service.launchAction(id, QStringLiteral("newWindow")));
        QCOMPARE(events, QStringList{QStringLiteral("start ") + action});

        // With the usage history off (General - Features) the app starts,
        // but under no key: nothing is told to KActivities.
        service.setReportsUse(false);
        events.clear();
        QVERIFY(service.launch(id));
        QCOMPARE(events, QStringList{QStringLiteral("start ")});
        service.setReportsUse(true);
    }

    // A .desktop file the menu does not list, run as an application, counts
    // - as Kicker and Kickoff count it: by KService's storage id of it, its
    // path. It was counted nowhere, never in the recents.
    void aDesktopFileOutsideTheMenuCounts()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("tool.desktop"));
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("[Desktop Entry]\nType=Application\nName=Tool\nExec=true\n");
        file.close();
        AppResolver::Target app;
        app.documentUrl = QUrl::fromLocalFile(path);
        app.desktopApplication = true;
        QCOMPARE(LaunchService::launchKey(app), KService(path).storageId());
        QCOMPARE(LaunchService::launchKey(app), path);
        // Not run - opened as text, as an untrusted link is: not counted.
        app.desktopApplication = false;
        QVERIFY(LaunchService::launchKey(app).isEmpty());
    }

    // A .desktop file outside the menu - an app by its path, or a link - has
    // its file's properties, not a menu entry; a document is a file, not one
    // of these.
    void anAppFileIsNoFileButHasProperties()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("tool.desktop"));
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("[Desktop Entry]\nType=Application\nName=Tool\nExec=true\n");
        file.close();
        LaunchService service;
        const QString id = QStringLiteral("applications:") + path;
        QVERIFY(service.isAppFile(id));
        QVERIFY(!service.isFile(id));
        const QString notes = dir.filePath(QStringLiteral("notes.txt"));
        QFile text(notes);
        QVERIFY(text.open(QIODevice::WriteOnly));
        text.close();
        QVERIFY(!service.isAppFile(notes));
        QVERIFY(!service.isAppFile(QStringLiteral("org.kde.nonexistent.desktop")));
        // A link by its .desktop file too: no menu entry, its properties.
        const QString link = dir.filePath(QStringLiteral("site.desktop"));
        QFile linkFile(link);
        QVERIFY(linkFile.open(QIODevice::WriteOnly));
        linkFile.write("[Desktop Entry]\nType=Link\nName=Site\nURL=https://kde.org/\n");
        linkFile.close();
        QVERIFY(service.isAppFile(QStringLiteral("applications:") + link));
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

    void unresolvableLaunchStartsNothing()
    {
        int started = 0;
        LaunchService service([&started](const AppResolver::Target &, const QString &) {
            ++started;
        });
        QVERIFY(!service.launch(QString()));
        QVERIFY(!service.launch(QStringLiteral("appgrid-test-nonexistent.desktop")));
        QTRY_VERIFY(!AppResolver::resolve(QStringLiteral("/nonexistent/appgrid-test/notes.txt")).isValid());
        QVERIFY(!service.launch(QStringLiteral("/nonexistent/appgrid-test/notes.txt")));
        QVERIFY(!service.launchAction(QStringLiteral("appgrid-test-nonexistent.desktop"), QStringLiteral("x")));
        QVERIFY(!service.launchAction(QString(), QStringLiteral("x")));
        QCOMPARE(started, 0);
        QVERIFY(service.appActions(QStringLiteral("appgrid-test-nonexistent.desktop")).isEmpty());
    }

    // Last: it reads KSycoca, which then misses an app another test writes
    // in the same second.
    // A file favourite has "Open With" and "Properties", as Kickoff's file
    // menu (#243): the applications KDE lists for its type, the preferred
    // first. An app, a web link or a .desktop file has neither.
    void aFileOpensWithWhatKdeListsForItsType()
    {
        QTemporaryDir dir;
        const QString notes = dir.filePath(QStringLiteral("notes.txt"));
        QFile f(notes);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("x");
        f.close();
        LaunchService service;
        QVERIFY(service.isFile(notes));
        QVERIFY(!service.isFile(QStringLiteral("https://kde.org/")));
        QVERIFY(!service.isFile(dir.filePath(QStringLiteral("x.desktop"))));
        QVERIFY(!service.isFile(QStringLiteral("applications:org.kde.konsole.desktop")));
        QStringList expected;
        for (const KService::Ptr &app : KApplicationTrader::queryByMimeType(QStringLiteral("text/plain"))) {
            expected.append(app->entryPath());
        }
        QStringList listed;
        for (const QVariant &entry : service.openWithFor(notes)) {
            listed.append(entry.toMap().value(QStringLiteral("entryPath")).toString());
        }
        QCOMPARE(listed, expected);
        QVERIFY(service.openWithFor(QStringLiteral("https://kde.org/")).isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestLaunchService)

#include "test_launchservice.moc"
