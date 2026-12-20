/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    MenuStore rebuilds KSycoca off the UI thread: with a menu of thousands
    of apps a rebuild takes long enough to see, and the UI thread - a timer
    ticking every few milliseconds - must not stop for it while an edit
    goes through, up to KDE saying databaseChanged with the edit in it.
*/

#include "menu/menuedits.h"
#include "menu/menuscanner.h"
#include "menu/menustore.h"

#include <KSycoca>
#include <QDir>
#include <QElapsedTimer>
#include <QSaveFile>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

#include <QTimer>
#include <limits>

namespace
{
constexpr int kApps = 3000;
// KSycoca checks at most every ~1.5 s: waited out before each check.
constexpr int kInterval = 2000;

void writeFile(const QString &path, const QByteArray &content)
{
    QDir().mkpath(QFileInfo(path).path());
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(content) != content.size() || !file.commit()) {
        qFatal("cannot write the test data");
    }
}

const QByteArray kHeader =
    "<!DOCTYPE Menu PUBLIC \"-//freedesktop//DTD Menu 1.0//EN\" "
    "\"http://www.freedesktop.org/standards/menu-spec/1.0/menu.dtd\">\n";
}

class TestMenuRebuild : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_system;

    static bool inUtilities(const QString &id)
    {
        for (const auto &entry : MenuScanner::scan().occurrences) {
            if (entry.storageId == id && entry.folders.value(0) == QLatin1String("Utilities/")) {
                return true;
            }
        }
        return false;
    }

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        qputenv("XDG_DATA_DIRS", (m_system.path() + QStringLiteral("/data")).toUtf8());
        qputenv("XDG_CONFIG_DIRS", (m_system.path() + QStringLiteral("/config")).toUtf8());
        qputenv("XDG_MENU_PREFIX", "appgrid-menurebuild-");
        writeFile(m_system.path() + QStringLiteral("/config/menus/appgrid-menurebuild-applications.menu"),
                  kHeader
                      + "<Menu><Name>Applications</Name><DefaultAppDirs/><DefaultDirectoryDirs/>"
                        "<Menu><Name>Utilities</Name><Include><Category>Utility</Category></Include></Menu>"
                        "<MergeFile>applications-kmenuedit.menu</MergeFile></Menu>\n");
        for (int i = 0; i < kApps; ++i) {
            writeFile(m_system.path() + QStringLiteral("/data/applications/rebuild-%1.desktop").arg(i),
                      "[Desktop Entry]\nType=Application\nName=App " + QByteArray::number(i) + "\nExec=true\nCategories=Utility;\n");
        }
        const MenuStore store;
        QFile::remove(store.menuFile());
        KSycoca::self()->ensureCacheValid();
        QVERIFY(inUtilities(QStringLiteral("rebuild-1.desktop")));
    }

    void cleanupTestCase()
    {
        QFile::remove(MenuStore().menuFile());
    }

    void theUiThreadDoesNotStopForTheRebuild()
    {
        const MenuStore probe;
        // What a rebuild costs on the UI thread: the menu file written, and
        // KSycoca asked here.
        writeFile(probe.menuFile(), kHeader + "<Menu><Menu><Name>Utilities</Name><Exclude><Filename>rebuild-1.desktop</Filename></Exclude></Menu></Menu>\n");
        QTest::qWait(kInterval);
        QElapsedTimer onTheUiThread;
        onTheUiThread.start();
        KSycoca::self()->ensureCacheValid();
        const qint64 rebuild = onTheUiThread.elapsed();
        QVERIFY2(!inUtilities(QStringLiteral("rebuild-1.desktop")), "the rebuild on the UI thread was not done");
        if (rebuild < 40) {
            QSKIP(qPrintable(QStringLiteral("a rebuild of %1 apps takes %2 ms here: too fast to tell a stop from none").arg(kApps).arg(rebuild)));
        }

        // The same through MenuStore: the UI thread ticks meanwhile. Three
        // rounds, the best one counts: one stop of a loaded machine (a CI
        // runner) is not the rebuild's (review 2026-12-20, K13).
        MenuStore store;
        qint64 bestStop = std::numeric_limits<qint64>::max();
        for (int round = 2; round <= 4; ++round) {
            QTest::qWait(kInterval);
            QElapsedTimer sinceTick;
            qint64 longestStop = 0;
            QTimer tick;
            tick.setInterval(5);
            connect(&tick, &QTimer::timeout, this, [&] {
                longestStop = std::max(longestStop, sinceTick.restart());
            });
            QSignalSpy changed(KSycoca::self(), &KSycoca::databaseChanged);
            const QString app = QStringLiteral("rebuild-%1.desktop").arg(round);
            sinceTick.start();
            tick.start();
            QVERIFY(store.edit([&app](MenuDocument document) {
                return std::optional(MenuEdits::removeApp(std::move(document), app, QStringLiteral("Utilities/")));
            }));
            QTRY_VERIFY_WITH_TIMEOUT(!changed.isEmpty(), 10000);
            tick.stop();
            QVERIFY(!inUtilities(app));
            bestStop = std::min(bestStop, longestStop);
        }
        qInfo() << "rebuild on the UI thread:" << rebuild << "ms; longest UI stop through MenuStore, best of three:" << bestStop << "ms";
        QVERIFY2(bestStop < rebuild / 2, qPrintable(QStringLiteral("the UI thread stopped for %1 ms; a rebuild on it takes %2 ms").arg(bestStop).arg(rebuild)));
    }
};

QTEST_GUILESS_MAIN(TestMenuRebuild)

#include "test_menurebuild.moc"
