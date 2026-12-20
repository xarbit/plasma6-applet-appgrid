/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Two launchers, two processes - the panel applet and the daemon, or two
    applets - on one KActivities and one appgridrc: whatever one does to
    the favourites, the other shows the same, and neither undoes the other
    (#243, stage 5). Each process has its own FavoritesStore, KActivities
    client and DocumentInfo, so in-process tests cannot show a drift.

    The test is one process; it starts itself again with --peer as the
    other, which runs its own AppGridController and takes one command per
    line on stdin, answering one line. Favourites are files: an app not
    installed is hidden. Runs through run-with-activities.sh (private bus,
    throwaway home).
*/

#include "appgridconfig.h"
#include "core/appgridcontroller.h"
#include "favorites/appgridfavoritesmodel.h"
#include "favorites/documentinfo.h"
#include "favorites/favoritesgroupedmodel.h"
#include "favorites/webicons.h"

#include <PlasmaActivities/Stats/Query>
#include <PlasmaActivities/Stats/ResultModel>
#include <PlasmaActivities/Stats/Terms>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QProcess>
#include <QStandardPaths>
#include <QTest>
#include <QThread>
#include <QTimer>

#include <cstdio>
#include <poll.h>
#include <unistd.h>

namespace KAStats = KActivities::Stats;
namespace KASTerms = KActivities::Stats::Terms;

namespace
{
// What a launcher shows and keeps, in one line: the stored arrangement
// ("[name:member,member]" for a folder) and the favourites it shows.
QString stateOf(AppGridController &controller)
{
    FavoritesGroupedModel *grouped = controller.favoritesGroupedModel();
    QStringList parts;
    const auto &layout = grouped->layout();
    for (const QString &token : layout.tokens) {
        if (FavoritesFolderLogic::isFolderToken(token)) {
            const int idx = FavoritesFolderLogic::folderIndex(layout, FavoritesFolderLogic::tokenPayload(token));
            if (idx >= 0) {
                const auto &f = layout.folders.at(idx);
                parts.append(QLatin1Char('[') + f.name + QLatin1Char(':') + f.members.join(QLatin1Char(',')) + QLatin1Char(']'));
            }
        } else {
            parts.append(FavoritesFolderLogic::tokenPayload(token));
        }
    }
    QStringList shown;
    for (const QString &id : controller.favoritesModel()->favoriteIds()) {
        if (grouped->isFavorite(id)) {
            shown.append(grouped->canonicalId(id));
        }
    }
    shown.sort();
    return parts.join(QLatin1Char(' ')) + QStringLiteral(" | ") + shown.join(QLatin1Char(' '));
}

// The other launcher: one command per line, one answer per line.
int runPeer(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    // Resident, as the daemon is (its ResidentQuitGuard): with no window,
    // the first KIO job to finish would quit it (Qt's quit lock).
    QCoreApplication::setQuitLockEnabled(false);
    AppGridController controller;
    AppGridConfig config; // the favourites on, as by default
    controller.setConfig(&config);
    FavoritesGroupedModel *grouped = controller.favoritesGroupedModel();
    QByteArray pending;
    const auto handle = [&](const QString &line) {
        const QStringList words = line.split(QLatin1Char(' '));
        const QString cmd = words.value(0);
        QString answer = QStringLiteral("ok");
        if (cmd == QLatin1String("quit")) {
            QCoreApplication::quit();
            return;
        } else if (cmd == QLatin1String("ready")) {
            answer = controller.favoritesModel()->enabled() ? QStringLiteral("yes") : QStringLiteral("no");
        } else if (cmd == QLatin1String("state")) {
            answer = stateOf(controller);
        } else if (cmd == QLatin1String("add")) {
            grouped->addFavorites({words.value(1)});
        } else if (cmd == QLatin1String("into")) {
            grouped->addToFolder(words.value(1), words.value(2));
        } else if (cmd == QLatin1String("remove")) {
            grouped->removeFavorite(words.value(1));
        } else if (cmd == QLatin1String("folder")) {
            answer = grouped->createEmptyFolder(words.value(1));
        } else if (cmd == QLatin1String("stale")) {
            // Blocked as a busy process is: what the other saves meanwhile
            // is not read - its notice waits in the queue - then its folder.
            QThread::msleep(words.value(2).toULong());
            answer = grouped->createEmptyFolder(words.value(1));
        } else if (cmd == QLatin1String("rename")) {
            grouped->renameFolder(words.value(1), words.value(2));
        } else {
            answer = QStringLiteral("unknown ") + line;
        }
        std::fputs(qPrintable(answer + QLatin1Char('\n')), stdout);
        std::fflush(stdout);
    };
    // ponytail: polled every 20 ms - plain, and enough for a test.
    QTimer reader;
    QObject::connect(&reader, &QTimer::timeout, &app, [&]() {
        pollfd fd{STDIN_FILENO, POLLIN, 0};
        if (::poll(&fd, 1, 0) <= 0) {
            return;
        }
        char chunk[4096];
        const ssize_t n = ::read(STDIN_FILENO, chunk, sizeof chunk);
        if (n <= 0) {
            QCoreApplication::quit();
            return;
        }
        pending.append(chunk, n);
        qsizetype end = 0;
        while ((end = pending.indexOf('\n')) >= 0) {
            handle(QString::fromUtf8(pending.left(end)).trimmed());
            pending.remove(0, end + 1);
        }
    });
    reader.start(20);
    return QCoreApplication::exec();
}
}

class TestFavoritesDrift : public QObject
{
    Q_OBJECT

    QProcess m_peer;
    // Declared first: it outlives the controller that follows it.
    AppGridConfig m_hereConfig; // the favourites on, as by default
    std::unique_ptr<AppGridController> m_here;

    QString ask(const QString &command)
    {
        m_peer.write(command.toUtf8() + '\n');
        while (!m_peer.canReadLine()) {
            if (!m_peer.waitForReadyRead(10000)) {
                return QStringLiteral("<no answer to ") + command + QLatin1Char('>');
            }
        }
        QByteArray line = m_peer.readLine();
        line.chop(1); // the newline; nothing else - a state may end in spaces
        return QString::fromUtf8(line);
    }
    QString here()
    {
        return stateOf(*m_here);
    }
    FavoritesGroupedModel *grouped()
    {
        return m_here->favoritesGroupedModel();
    }
    static QString file(const char *name)
    {
        const QString path = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/drift/") + QLatin1String(name);
        QDir().mkpath(QFileInfo(path).absolutePath());
        QFile f(path);
        if (f.open(QIODevice::WriteOnly)) {
            f.write("x");
        }
        return path;
    }
    // Both launchers show and keep the same, and it is @p expected.
    void bothAre(const QString &expected)
    {
        QTRY_COMPARE_WITH_TIMEOUT(here(), expected, 10000);
        QTRY_COMPARE_WITH_TIMEOUT(ask(QStringLiteral("state")), expected, 10000);
    }
    // Every favourite unlinked, every folder dissolved: each test starts
    // from nothing.
    void clean()
    {
        for (const QString &id : m_here->favoritesModel()->favoriteIds()) {
            grouped()->removeFavorite(id);
        }
        QTRY_VERIFY(m_here->favoritesModel()->favoriteIds().isEmpty());
        // A copy: each ungroup changes the store's list.
        QStringList folders;
        for (const auto &f : grouped()->layout().folders) {
            folders.append(f.id);
        }
        for (const QString &id : std::as_const(folders)) {
            grouped()->ungroupFolder(id);
        }
        bothAre(QStringLiteral(" | "));
    }

private Q_SLOTS:
    void initTestCase()
    {
        if (!qEnvironmentVariableIsSet("APPGRID_TEST_PRIVATE_BUS")) {
            QSKIP("two launchers on one kactivitymanagerd: run through run-with-activities.sh");
        }
        m_here = std::make_unique<AppGridController>();
        m_here->setConfig(&m_hereConfig);
        m_peer.setProcessChannelMode(QProcess::ForwardedErrorChannel);
        m_peer.start(QCoreApplication::applicationFilePath(), {QStringLiteral("--peer")});
        QVERIFY(m_peer.waitForStarted());
        QTRY_VERIFY(m_here->favoritesModel()->enabled());
        QTRY_COMPARE_WITH_TIMEOUT(ask(QStringLiteral("ready")), QStringLiteral("yes"), 10000);
    }

    void init()
    {
        clean();
    }

    void cleanupTestCase()
    {
        if (m_peer.state() == QProcess::Running) {
            ask(QStringLiteral("quit"));
            m_peer.waitForFinished(5000);
        }
        m_here.reset();
    }

    // Added there into a folder made here: in that folder here too.
    void anAddThereIntoAFolderHere()
    {
        const QString a = file("a.txt");
        const QString id = grouped()->createEmptyFolder(QStringLiteral("Work"));
        bothAre(QStringLiteral("[Work:] | "));
        QCOMPARE(ask(QStringLiteral("into %1 %2").arg(id, a)), QStringLiteral("ok"));
        bothAre(QStringLiteral("[Work:%1] | %1").arg(a));
        QCOMPARE(grouped()->folderOfMember(a), id);
    }

    // Reordered here: the same order there.
    void aReorderHere()
    {
        const QString a = file("a.txt");
        const QString b = file("b.txt");
        grouped()->addFavorites({a, b});
        bothAre(QStringLiteral("%1 %2 | %1 %2").arg(a, b));
        QVERIFY(grouped()->moveEntry(grouped()->indexOfApp(b), grouped()->indexOfApp(a)));
        bothAre(QStringLiteral("%2 %1 | %1 %2").arg(a, b));
    }

    // Unfavourited there: gone here too, its place forgotten in both.
    void aRemovalThere()
    {
        const QString a = file("a.txt");
        const QString b = file("b.txt");
        const QString id = grouped()->createEmptyFolder(QStringLiteral("Work"));
        grouped()->addToFolder(id, a);
        grouped()->addFavorites({b});
        bothAre(QStringLiteral("[Work:%1] %2 | %1 %2").arg(a, b));
        QCOMPARE(ask(QStringLiteral("remove %1").arg(a)), QStringLiteral("ok"));
        bothAre(QStringLiteral("[Work:] %1 | %1").arg(b));
    }

    // Unfavourited in Kickoff: hidden in both, its place kept in both; back,
    // it is back there.
    void aRemovalInKickoff()
    {
        const QString a = file("a.txt");
        const QString id = grouped()->createEmptyFolder(QStringLiteral("Work"));
        grouped()->addToFolder(id, a);
        bothAre(QStringLiteral("[Work:%1] | %1").arg(a));
        KAStats::ResultModel kickoff(KAStats::Query(KASTerms::LinkedResources) | KASTerms::Agent(QStringLiteral("org.kde.plasma.favorites.documents"))
                                     | KASTerms::Activity::global());
        const QString agent = QStringLiteral("org.kde.plasma.favorites.documents");
        kickoff.unlinkFromActivity(QUrl::fromLocalFile(a), KASTerms::Activity(QStringLiteral(":global")), KASTerms::Agent(agent));
        bothAre(QStringLiteral("[Work:%1] | ").arg(a));
        kickoff.linkToActivity(QUrl::fromLocalFile(a), KASTerms::Activity(QStringLiteral(":global")), KASTerms::Agent(agent));
        bothAre(QStringLiteral("[Work:%1] | %1").arg(a));
    }

    // Kickoff favourites a .desktop file from the desktop as an app by its
    // path, in the current activity ("applications:/…/x.desktop"); removed
    // here, it is gone in both and stays gone - it came back after the
    // wait for KActivities, as the document at that path had been unlinked
    // instead (#243).
    void anAppKickoffAddsByPathIsRemovedHere()
    {
        const QString path = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/drift/Tool.desktop");
        QDir().mkpath(QFileInfo(path).absolutePath());
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("[Desktop Entry]\nType=Application\nName=Tool\nExec=true\n");
        f.close();
        const QString id = QStringLiteral("applications:") + path;
        const QString agent = QStringLiteral("org.kde.plasma.favorites.applications");
        KAStats::ResultModel kickoff(KAStats::Query(KASTerms::LinkedResources) | KASTerms::Agent(agent) | KASTerms::Activity::current());
        kickoff.linkToActivity(QUrl(id), KASTerms::Activity::current(), KASTerms::Agent(agent));
        QTRY_VERIFY(grouped()->isFavorite(id));
        QTRY_COMPARE_WITH_TIMEOUT(ask(QStringLiteral("state")).contains(path), true, 10000);
        grouped()->removeFavorite(id);
        bothAre(QStringLiteral(" | "));
        QTest::qWait(6000); // past the wait for KActivities to carry it out
        bothAre(QStringLiteral(" | "));
        QVERIFY(!m_here->favoritesModel()->favoriteIds().contains(id));
    }

    // The owner's two web links as Kickoff and AppGrid stored them (#243):
    // one in the current activity, one global with unencoded non-ASCII in
    // its query. Shown in the favourites grid, and after a restart too.
    void webLinksAsTheOwnerHasThem()
    {
        const QString google = QStringLiteral("https://www.google.com/");
        const QString amazon = QString::fromUtf8(
            "https://www.amazon.de/"
            "s?k=Kobold+EB400+Rundbürste+soft&__mk_de_DE=ÅMÅŽÕÑ&crid=3P9MXPKQF3G95&sprefix=kobold+eb400+rundbürste+soft%2Caps%2C156&ref=nb_sb_noss_1");
        // Web icons on, and both already cached: their icon is known at once.
        DocumentInfo::instance()->setWebIconsEnabled(true);
        for (const QString &link : {google, amazon}) {
            const QString cached = WebIcons::cachePath(QUrl(link));
            QDir().mkpath(QFileInfo(cached).absolutePath());
            QImage icon(32, 32, QImage::Format_ARGB32);
            icon.fill(Qt::red);
            QVERIFY(icon.save(cached, "PNG"));
        }
        const QString agent = QStringLiteral("org.kde.plasma.favorites.documents");
        KAStats::ResultModel raw(KAStats::Query(KASTerms::LinkedResources) | KASTerms::Agent(agent) | KASTerms::Activity::any());
        raw.linkToActivity(QUrl(google), KASTerms::Activity::current(), KASTerms::Agent(agent));
        raw.linkToActivity(QUrl(amazon), KASTerms::Activity(QStringLiteral(":global")), KASTerms::Agent(agent));
        QTRY_COMPARE(m_here->favoritesModel()->count(), 2);
        QTRY_VERIFY(grouped()->indexOfApp(google) >= 0);
        QTRY_VERIFY(grouped()->indexOfApp(amazon) >= 0);
        m_here.reset();
        m_here = std::make_unique<AppGridController>();
        m_here->setConfig(&m_hereConfig);
        QTRY_VERIFY(m_here->favoritesModel()->enabled());
        QTRY_COMPARE(m_here->favoritesModel()->count(), 2);
        QTRY_VERIFY(grouped()->indexOfApp(google) >= 0);
        QTRY_VERIFY(grouped()->indexOfApp(amazon) >= 0);
    }

    // One edits here, the other there right after, before either has
    // seen the other's: neither edit is lost.
    void editsInQuickSuccession()
    {
        const QString a = file("a.txt");
        const QString id = grouped()->createEmptyFolder(QStringLiteral("Work"));
        bothAre(QStringLiteral("[Work:] | "));
        grouped()->renameFolder(id, QStringLiteral("Desk"));
        QCOMPARE(ask(QStringLiteral("into %1 %2").arg(id, a)), QStringLiteral("ok"));
        bothAre(QStringLiteral("[Desk:%1] | %1").arg(a));
    }

    // Both make a folder, the other before it has read this one's: both
    // write the top level's order (one key) - each made on what is stored,
    // both keep their place; made on its older copy, the other's order
    // left this one's folder out, and it fell to the end.
    void twoFoldersOneNotYetRead()
    {
        m_peer.write("stale Theirs 800\n"); // busy from now, then its folder
        QTest::qWait(100);
        const QString mine = grouped()->createEmptyFolder(QStringLiteral("Mine")); // saved at once
        QVERIFY(m_peer.waitForReadyRead(10000));
        QByteArray theirs = m_peer.readLine();
        QVERIFY(theirs.startsWith("f-"));
        bothAre(QStringLiteral("[Mine:] [Theirs:] | "));
        QVERIFY(grouped()->indexOfFolder(mine) >= 0);
    }
};

int main(int argc, char **argv)
{
    if (argc > 1 && qstrcmp(argv[1], "--peer") == 0) {
        return runPeer(argc, argv);
    }
    QGuiApplication app(argc, argv);
    TestFavoritesDrift test;
    QTEST_SET_MAIN_SOURCE_PATH
    return QTest::qExec(&test, argc, argv);
}

#include "test_favoritesdrift.moc"
