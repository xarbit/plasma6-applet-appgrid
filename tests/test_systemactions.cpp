/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    SystemActions: the parts that need no running desktop — the shell list,
    empty commands doing nothing, the directory listing and the system info a
    bug report carries.
*/

#include "apps/appresolver.h"
#include "system/systemactions.h"

#include <QClipboard>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

class TestSystemActions : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    // Text goes to the clipboard (review 2026-12-14 second round, Z4-GLM).
    void copyTextReachesTheClipboard()
    {
        SystemActions actions;
        actions.copyText(QStringLiteral("/usr/share/applications/kate.desktop"));
        QCOMPARE(QGuiApplication::clipboard()->text(), QStringLiteral("/usr/share/applications/kate.desktop"));
    }

    void availableShellsExist()
    {
        SystemActions actions;
        const QStringList shells = actions.availableShells();
        for (const QString &shell : shells) {
            QVERIFY2(QFile::exists(shell), qPrintable(shell));
            QVERIFY(shell.startsWith(QLatin1Char('/')));
        }
    }

    void emptyCommandsDoNothing()
    {
        // Nothing to assert beyond not starting a process or crashing.
        SystemActions actions;
        actions.runCommand(QStringLiteral("   "));
        actions.runInTerminal(QString());
        actions.addToDesktop(QString());
        actions.openInDiscover(QString());
        QVERIFY(!actions.canManageInDiscover(QString()));
    }

    // Discover switched off (General - Features): not there, whatever is
    // installed - nothing of it is looked up or loaded.
    void discoverSwitchedOffIsNotThere()
    {
        // Opening recorded, never done: no Discover, no AppStream pool here
        // (review 2026-12-20, S7).
        QStringList opened;
        SystemActions actions([&opened](const KService::Ptr &service, QObject *) {
            opened << service->storageId();
        });
        const bool installed = actions.isDiscoverAvailable();
        const QString app = QStringLiteral("org.kde.dolphin.desktop");
        actions.setDiscoverEnabled(false);
        QVERIFY(!actions.isDiscoverAvailable());
        QVERIFY(!actions.canManageInDiscover(app));
        actions.openInDiscover(app);
        QVERIFY2(opened.isEmpty(), "switched off: nothing opened");
        actions.setDiscoverEnabled(true);
        QCOMPARE(actions.isDiscoverAvailable(), installed);
        if (installed && AppResolver::serviceOf(app)) {
            actions.openInDiscover(app);
            QCOMPARE(opened, QStringList{app});
        }
    }

    // A launcher of that name already on the desktop may be the user's own
    // edited copy: adding the app again must not delete it.
    void addToDesktopKeepsAnExistingFile()
    {
        QTemporaryDir home;
        QVERIFY(home.isValid());
        // HOME and XDG_CONFIG_HOME both: the real user-dirs.dirs may name
        // another desktop directory (D11-GLM).
        // Restored however the test ends: a failed QVERIFY returns at once,
        // and left HOME in a deleted directory for the rest of the binary
        // (review 2026-12-15, D13-SO).
        const QByteArray oldHome = qgetenv("HOME");
        const QByteArray oldConfig = qgetenv("XDG_CONFIG_HOME");
        const auto restore = qScopeGuard([&oldHome, &oldConfig] {
            qputenv("HOME", oldHome);
            if (oldConfig.isNull()) {
                qunsetenv("XDG_CONFIG_HOME");
            } else {
                qputenv("XDG_CONFIG_HOME", oldConfig);
            }
        });
        qputenv("HOME", home.path().toUtf8());
        qputenv("XDG_CONFIG_HOME", home.filePath(QStringLiteral("config")).toUtf8());
        const QString desktop = home.filePath(QStringLiteral("Desktop"));
        QVERIFY(QDir().mkpath(desktop));
        QFile mine(desktop + QStringLiteral("/appgrid-test.desktop"));
        QVERIFY(mine.open(QIODevice::WriteOnly));
        mine.write("mine");
        mine.close();
        QFile source(home.filePath(QStringLiteral("appgrid-test.desktop")));
        QVERIFY(source.open(QIODevice::WriteOnly));
        source.write("[Desktop Entry]\nType=Application\nName=Test\nExec=true\n");
        source.close();

        SystemActions actions;
        // Already there: the menu offers nothing (D13-DS).
        const bool onDesktop = actions.isOnDesktop(source.fileName());
        const bool otherOnDesktop = actions.isOnDesktop(home.filePath(QStringLiteral("other.desktop")));
        actions.addToDesktop(source.fileName());
        // And one not there yet is copied there.
        QFile other(home.filePath(QStringLiteral("other.desktop")));
        QVERIFY(other.open(QIODevice::WriteOnly));
        other.write("[Desktop Entry]\nType=Application\nName=Other\nExec=true\n");
        other.close();
        actions.addToDesktop(other.fileName());
        QVERIFY(QFile::exists(desktop + QStringLiteral("/other.desktop")));
        QVERIFY(onDesktop);
        QVERIFY(!otherOnDesktop);
        QVERIFY(mine.open(QIODevice::ReadOnly));
        QCOMPARE(mine.readAll(), QByteArray("mine"));
    }

    // Whether a Folder View desktop exists is read from Plasma's layout each
    // time the menu opens: a desktop switched to Folder View (or away) while
    // the daemon runs must show, not the layout of when it started.
    void canAddToDesktopFollowsTheLayout()
    {
        QStandardPaths::setTestModeEnabled(true);
        const auto testModeOff = qScopeGuard([] {
            QStandardPaths::setTestModeEnabled(false);
        });
        const QString path =
            QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/") + QString(AppGrid::ShellLayout::AppletsConfig);
        QDir().mkpath(QFileInfo(path).path());
        const auto writeLayout = [&path](const QByteArray &plugin) {
            QFile file(path);
            QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
            file.write("[Containments][1]\nplugin=" + plugin + "\n");
        };
        writeLayout("org.kde.plasma.folder");
        SystemActions actions;
        QVERIFY(actions.canAddToDesktop());
        writeLayout("org.kde.desktopcontainment");
        QVERIFY(!actions.canAddToDesktop());
        QFile::remove(path);
    }

    void listsDirectory()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QFile file(dir.filePath(QStringLiteral("note.txt")));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.close();
        QVERIFY(QDir(dir.path()).mkdir(QStringLiteral("zfolder")));

        // Listed through KIO, off the GUI thread: the answer is a signal.
        SystemActions actions;
        QSignalSpy listed(&actions, &SystemActions::directoryListed);
        actions.requestDirectoryListing(dir.path());
        QVERIFY(listed.wait(10000));
        QCOMPARE(listed.first().at(0).toString(), dir.path());
        QStringList names;
        const QVariantList entries = listed.first().at(1).toList();
        for (const QVariant &entry : entries) {
            names.append(entry.toMap().value(QStringLiteral("name")).toString());
        }
        QVERIFY(names.contains(QStringLiteral("note.txt")));
        // Folders first, with the folder icon, though "zfolder" sorts last.
        const int folder = names.indexOf(QStringLiteral("zfolder"));
        QVERIFY(folder >= 0 && folder < names.indexOf(QStringLiteral("note.txt")));
        QCOMPARE(entries.at(folder).toMap().value(QStringLiteral("icon")).toString(), QStringLiteral("folder"));
    }

    // Neither the path nor its parent exists: an empty answer, not none.
    void listsNothingForAMissingPath()
    {
        SystemActions actions;
        QSignalSpy listed(&actions, &SystemActions::directoryListed);
        actions.requestDirectoryListing(QStringLiteral("/nonexistent-appgrid-xyz/sub"));
        QVERIFY(listed.wait(10000));
        QVERIFY(listed.first().at(1).toList().isEmpty());
    }

    // "/" alone: what the browser asks for the moment the user types it.
    void listsTheRoot()
    {
        SystemActions actions;
        QSignalSpy listed(&actions, &SystemActions::directoryListed);
        actions.requestDirectoryListing(QStringLiteral("/"));
        QVERIFY(listed.wait(10000));
        QCOMPARE(listed.first().at(0).toString(), QStringLiteral("/"));
        QStringList names;
        for (const QVariant &entry : listed.first().at(1).toList()) {
            names.append(entry.toMap().value(QStringLiteral("name")).toString());
        }
        QVERIFY2(names.contains(QStringLiteral("usr")), qPrintable(names.join(u',')));
    }

    // A path that is not a directory lists its parent, filtered by the last
    // component; a newer request replaces one still running.
    void listsPartialPathAndKeepsTheNewestRequest()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        for (const char *name : {"first.txt", "second.log"}) {
            QFile file(dir.filePath(QLatin1String(name)));
            QVERIFY(file.open(QIODevice::WriteOnly));
        }

        SystemActions actions;
        QSignalSpy listed(&actions, &SystemActions::directoryListed);
        actions.requestDirectoryListing(dir.path());
        actions.requestDirectoryListing(dir.filePath(QStringLiteral("fir")));
        QVERIFY(listed.wait(10000));
        QTest::qWait(200); // a killed request must not answer late
        QCOMPARE(listed.count(), 1);
        QCOMPARE(listed.first().at(0).toString(), dir.filePath(QStringLiteral("fir")));
        const QVariantList entries = listed.first().at(1).toList();
        QCOMPARE(entries.size(), 1);
        QCOMPARE(entries.first().toMap().value(QStringLiteral("name")).toString(), QStringLiteral("first.txt"));
    }

    void systemInfoForReports()
    {
        SystemActions actions;
        const QVariantMap info = actions.systemInfo(QStringLiteral("Standalone"));
        QCOMPARE(info.value(QStringLiteral("variant")).toString(), QStringLiteral("Standalone"));
        QCOMPARE(info.value(QStringLiteral("appgridVersion")).toString(), QStringLiteral(APPGRID_VERSION));
        for (const char *key : {"plasmaVersion", "kfVersion", "qtVersion", "sessionType", "installType"}) {
            QVERIFY2(!info.value(QLatin1String(key)).toString().isEmpty(), key);
        }
    }
};

QTEST_MAIN(TestSystemActions)
#include "test_systemactions.moc"
