/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    RunnerResults: the app a services-runner result stands for, and the
    favourite runners read from krunnerrc.
*/

#include <KConfigGroup>
#include <KSharedConfig>

#include <QFile>
#include <QList>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

#include "search/runnerresults.h"

using namespace RunnerResults;

class TestRunnerResults : public QObject
{
    Q_OBJECT

private:
    // Write @p contents to a file in @p dir and return its path.
    static QString writeFile(const QTemporaryDir &dir, const QString &contents)
    {
        const QString path = dir.filePath(QStringLiteral("config"));
        QFile file(path);
        if (file.open(QIODevice::WriteOnly)) {
            file.write(contents.toUtf8());
        }
        return path;
    }

private Q_SLOTS:
    // The applications directories the paths below stand in: the ones the
    // session has (XDG_DATA_HOME, XDG_DATA_DIRS), read when asked.
    void initTestCase()
    {
        qputenv("XDG_DATA_HOME", "/home/u/.local/share");
        qputenv("XDG_DATA_DIRS", "/usr/share");
    }

    void desktopPathFromRunnerUrls_findsFirstDesktop()
    {
        const QList<QUrl> urls{QUrl::fromLocalFile(QStringLiteral("/tmp/note.txt")),
                               QUrl::fromLocalFile(QStringLiteral("/usr/share/applications/org.kde.kate.desktop"))};
        QCOMPARE(desktopPathFromRunnerUrls(QVariant::fromValue(urls)), QStringLiteral("/usr/share/applications/org.kde.kate.desktop"));
    }

    void desktopPathFromRunnerUrls_emptyWhenNoDesktop()
    {
        const QList<QUrl> urls{QUrl::fromLocalFile(QStringLiteral("/tmp/note.txt"))};
        QVERIFY(desktopPathFromRunnerUrls(QVariant::fromValue(urls)).isEmpty());
        QVERIFY(desktopPathFromRunnerUrls(QVariant()).isEmpty());
    }

    // The desktop file ID: below applications/, "/" as "-" (review
    // 2026-12-13, B3-DS). Outside an applications/ dir it is no installed
    // app but a file (a file search's hit): no id, the runner opens it -
    // launched by its name, it started nothing or another app (review
    // 2026-12-22, B-App1).
    void desktopFileIdFollowsTheSpec()
    {
        QCOMPARE(RunnerResults::desktopFileId(QStringLiteral("/usr/share/applications/org.kde.kate.desktop")), QStringLiteral("org.kde.kate.desktop"));
        QCOMPARE(RunnerResults::desktopFileId(QStringLiteral("/usr/share/applications/kde/foo.desktop")), QStringLiteral("kde-foo.desktop"));
        QCOMPARE(RunnerResults::desktopFileId(QStringLiteral("/home/u/.local/share/applications/wine/Programs/Notepad.desktop")),
                 QStringLiteral("wine-Programs-Notepad.desktop"));
        QCOMPARE(RunnerResults::desktopFileId(QStringLiteral("/opt/foo/bar.desktop")), QString());
        // A file in a folder that only happens to be named applications is a
        // file, not an app: a file search hit there was dropped as a
        // duplicate, or Enter launched an app (review 2026-12-27, B2-DS).
        QCOMPARE(RunnerResults::desktopFileId(QStringLiteral("/home/u/src/x/applications/foo.desktop")), QString());
        QCOMPARE(RunnerResults::desktopFileId(QStringLiteral("/usr/share/doc/applications/foo.desktop")), QString());
        const QList<QUrl> onTheDesktop{QUrl::fromLocalFile(QStringLiteral("/home/u/Desktop/org.kde.kate.desktop"))};
        QCOMPARE(RunnerResults::runnerStorageId(QVariant::fromValue(onTheDesktop)), QString());
        const QList<QUrl> urls{QUrl::fromLocalFile(QStringLiteral("/usr/share/applications/kde/foo.desktop"))};
        QCOMPARE(RunnerResults::runnerStorageId(QVariant::fromValue(urls)), QStringLiteral("kde-foo.desktop"));
    }

    void readRunnerFavorites_readsOrderedPluginList()
    {
        QTemporaryDir dir;
        auto cfg = KSharedConfig::openConfig(dir.filePath(QStringLiteral("krunnerrc")), KConfig::SimpleConfig);
        const QStringList arrangement{QStringLiteral("windows"), QStringLiteral("krunner_services"), QStringLiteral("krunner_systemsettings")};
        cfg->group(QStringLiteral("Plugins")).group(QStringLiteral("Favorites")).writeEntry("plugins", arrangement);

        // Order must be preserved exactly — it is the plugin arrangement.
        QCOMPARE(readRunnerFavorites(cfg), arrangement);
    }

    void readRunnerFavorites_emptyWhenUnsetOrNull()
    {
        QTemporaryDir dir;
        auto cfg = KSharedConfig::openConfig(dir.filePath(QStringLiteral("empty")), KConfig::SimpleConfig);
        QVERIFY(readRunnerFavorites(cfg).isEmpty()); // group/key absent
        QVERIFY(readRunnerFavorites(KSharedConfig::Ptr()).isEmpty()); // null config
    }
};

QTEST_GUILESS_MAIN(TestRunnerResults)
#include "test_runnerresults.moc"
