/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    AppGridFavoritesModel against a real kactivitymanagerd: the write path of
    the user's favourites (link, unlink, order, per-activity pins), which no
    pure test reaches. Runs only through run-with-activities.sh - a private
    bus and a throwaway XDG home - never against the user's session.
*/

#include "appgridfavoritesmodel.h"
#include "favoritekey.h"
#include "favoritesstore.h"
#include "launchstatestore.h"
#include "recentappsmodel.h"

#include <KService>
#include <KSharedConfig>
#include <KSycoca>
#include <PlasmaActivities/Consumer>
#include <PlasmaActivities/Controller>
#include <PlasmaActivities/Stats/Query>
#include <PlasmaActivities/Stats/ResultModel>
#include <PlasmaActivities/Stats/ResultSet>
#include <PlasmaActivities/Stats/Terms>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

#include <csignal>

namespace KAStats = KActivities::Stats;
namespace KASTerms = KActivities::Stats::Terms;

namespace
{
const QString kAgent = QStringLiteral("org.kde.plasma.favorites.applications");
// Documents are linked under their own agent, as Kickoff links them.
const QString kDocumentsAgent = QStringLiteral("org.kde.plasma.favorites.documents");

// Every resource linked under the applications agent, in any activity or
// globally: what kactivitymanagerd actually stores, independent of the model.
QStringList storedLinks()
{
    QStringList links;
    const auto results = KAStats::ResultSet(KAStats::Query(KASTerms::LinkedResources) | KASTerms::Agent({kAgent, kDocumentsAgent}) | KASTerms::Activity::any()
                                            | KASTerms::Type::any() | KASTerms::Limit(100));
    for (const auto &result : results) {
        links.append(result.resource());
    }
    links.sort();
    links.removeDuplicates();
    return links;
}
}

class TestFavoritesModel : public QObject
{
    Q_OBJECT

private:
    QString m_applications;
    int m_client = 0;

    void writeApp(const QString &id)
    {
        QFile file(m_applications + QLatin1Char('/') + id);
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write("[Desktop Entry]\nType=Application\nName=" + id.toUtf8() + "\nExec=true\n");
    }

    static bool installed(const QString &id)
    {
        KSycoca::self()->ensureCacheValid();
        return KService::serviceByStorageId(id);
    }

    // A model on a fresh client id, so each test orders its own rows.
    std::unique_ptr<AppGridFavoritesModel> makeModel()
    {
        auto model = std::make_unique<AppGridFavoritesModel>();
        model->initForClient(QStringLiteral("appgrid-test-%1").arg(++m_client));
        return model;
    }

    static QStringList ids(const AppGridFavoritesModel &model)
    {
        return model.favoriteIds();
    }

private Q_SLOTS:
    void initTestCase()
    {
        if (!qEnvironmentVariableIsSet("APPGRID_TEST_PRIVATE_BUS")) {
            QSKIP("talks to kactivitymanagerd: run through run-with-activities.sh (private bus, throwaway home)");
        }
        m_applications = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/applications");
        QVERIFY(QDir().mkpath(m_applications));
        for (const char *id : {"fav-a.desktop", "fav-b.desktop", "fav-c.desktop", "fav-gone.desktop"}) {
            writeApp(QString::fromLatin1(id));
        }
        KSycoca::self()->ensureCacheValid();
        QVERIFY(installed(QStringLiteral("fav-a.desktop")));

        KActivities::Consumer consumer;
        QTRY_COMPARE_WITH_TIMEOUT(consumer.serviceStatus(), KActivities::Consumer::Running, 15000);
        QTRY_VERIFY(!consumer.currentActivity().isEmpty());
    }

    // A document favourite's stored form comes from its path alone: no stat,
    // no realpath on the GUI thread (a dead mount froze plasmashell). A
    // symlink is kept as it is - resolving it is what touched the file
    // (review 2026-12-14, C1-DS).
    void aDocumentKeyNeverTouchesTheFile()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString target = dir.filePath(QStringLiteral("real.txt"));
        QFile file(target);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.close();
        const QString link = dir.filePath(QStringLiteral("link.txt"));
        QVERIFY(QFile::link(target, link));
        QCOMPARE(AppGridFavoritesModel::storeId(link), link);
        QCOMPARE(AppGridFavoritesModel::storeId(dir.path() + QStringLiteral("/sub/../link.txt")), link);
        QCOMPARE(AppGridFavoritesModel::storeId(QStringLiteral("/no/such/dir/a.pdf")), QStringLiteral("/no/such/dir/a.pdf"));
    }

    void init()
    {
        // Start every test from an empty store.
        auto model = makeModel();
        QTRY_VERIFY(model->enabled());
        for (const QString &resource : storedLinks()) {
            model->removeFavorite(resource);
        }
        QTRY_VERIFY(storedLinks().isEmpty());
    }

    void addAndRemoveReachTheStore()
    {
        auto model = makeModel();
        QTRY_VERIFY(model->enabled());
        model->addFavorite(QStringLiteral("fav-a.desktop"));
        QTRY_COMPARE(ids(*model), QStringList{QStringLiteral("fav-a.desktop")});
        QVERIFY(model->isFavorite(QStringLiteral("fav-a.desktop")));
        QVERIFY(model->isFavorite(QStringLiteral("applications:fav-a.desktop")));
        QCOMPARE(storedLinks(), QStringList{QStringLiteral("applications:fav-a.desktop")});

        model->removeFavorite(QStringLiteral("fav-a.desktop"));
        QCOMPARE(model->count(), 0); // hidden at once
        // isFavorite() answers from a set kept across calls (review
        // 2026-12-14 second round, C5-DS): the removal reaches it at once.
        QVERIFY(!model->isFavorite(QStringLiteral("fav-a.desktop")));
        QTRY_VERIFY(storedLinks().isEmpty()); // and really unlinked
        // A second launcher (a fresh model) does not see it either.
        auto other = makeModel();
        QTRY_VERIFY(other->enabled());
        QTest::qWait(200);
        QCOMPARE(other->count(), 0);
    }

    // A dropped document: stored by its clean local path, whichever spelling
    // came in, found by either, and unlinked again (review 2026-12-14 second
    // round, C10-DS: the write path had no test).
    void aDocumentFavouriteIsStoredByItsPath()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("notes.txt"));
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("notes\n");
        file.close();

        auto model = makeModel();
        QTRY_VERIFY(model->enabled());
        model->addFavorite(QUrl::fromLocalFile(dir.path() + QStringLiteral("/./notes.txt")).toString());
        QTRY_COMPARE(storedLinks(), QStringList{path});
        QTRY_VERIFY(model->isFavorite(path));
        QVERIFY(model->isFavorite(QUrl::fromLocalFile(path).toString()));

        model->removeFavorite(QUrl::fromLocalFile(path).toString());
        QTRY_VERIFY(storedLinks().isEmpty());
        QVERIFY(!model->isFavorite(path));
    }

    // The recents row can leave out the favourites (#233): on its option
    // only, and following the favourites as they change.
    void recentsCanLeaveOutTheFavorites()
    {
        const QString favorite = QStringLiteral("fav-a.desktop");
        const QString other = QStringLiteral("fav-b.desktop");
        auto favorites = makeModel();
        QTRY_VERIFY(favorites->enabled());
        favorites->addFavorite(favorite);
        QTRY_VERIFY(favorites->isFavorite(favorite));

        LaunchStateStore store(KSharedConfig::openConfig(QString(), KConfig::SimpleConfig));
        // A jump-list action of the favourite counts as the favourite (review
        // 2026-12-13, C5-GLM).
        store.recordLaunch(favorite + QStringLiteral("?action=other-window"));
        store.recordLaunch(favorite);
        store.recordLaunch(other);
        RecentAppsModel recents;
        recents.setLaunchState(&store);
        recents.setFavorites(favorites.get());
        QCOMPARE(recents.rowCount(), 3); // off by default

        recents.setHideFavorites(true);
        QCOMPARE(recents.rowCount(), 1);
        QCOMPARE(recents.storageIdAt(0), other);

        favorites->removeFavorite(favorite);
        QTRY_COMPARE(recents.rowCount(), 3); // no longer a favourite: back
        favorites->addFavorite(favorite);
        QTRY_COMPARE(recents.rowCount(), 1);

        recents.setHideFavorites(false);
        QCOMPARE(recents.rowCount(), 3);
    }

    // A favourite jump-list action leaves the recents too: the favourite is
    // stored prefixed, the recents hold the bare id, and the two spellings
    // were not taken for one (review 2026-12-14 second round, C4-DS; #233).
    void recentsLeaveOutAFavouriteAction()
    {
        QTest::qWait(1100); // KSycoca compares directory times to the second
        QFile file(m_applications + QStringLiteral("/fav-act.desktop"));
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write("[Desktop Entry]\nType=Application\nName=Act\nExec=true\nActions=win;\n\n[Desktop Action win]\nName=Window\nExec=true\n");
        file.close();
        QTRY_VERIFY(installed(QStringLiteral("fav-act.desktop")));

        const QString action = QStringLiteral("fav-act.desktop?action=win");
        auto favorites = makeModel();
        QTRY_VERIFY(favorites->enabled());
        favorites->addFavorite(QStringLiteral("applications:") + action);
        QTRY_VERIFY(favorites->isFavorite(QStringLiteral("applications:") + action));

        LaunchStateStore store(KSharedConfig::openConfig(QString(), KConfig::SimpleConfig));
        store.recordLaunch(action);
        RecentAppsModel recents;
        recents.setLaunchState(&store);
        recents.setFavorites(favorites.get());
        recents.setHideFavorites(true);
        QCOMPARE(recents.rowCount(), 0);
        // Added again in the other spelling: still one favourite.
        favorites->addFavorite(action);
        QTest::qWait(300);
        QCOMPARE(storedLinks(), QStringList{QStringLiteral("applications:") + action});
    }

    // A model built while kactivitymanagerd is not up yet (a slow login)
    // says "enabled" with its favourites in: KAStats reads the database
    // itself, so even the query built before the service came up has the
    // rows. Review 2026-12-14 (second round) C1-DS took it for empty, which
    // would have shown "No favorites yet" over a full list; this keeps it so.
    void aLateServiceNeverReportsNoFavorites()
    {
        {
            auto first = makeModel();
            QTRY_VERIFY(first->enabled());
            first->addFavorite(QStringLiteral("fav-a.desktop"));
            QTRY_COMPARE(ids(*first), QStringList{QStringLiteral("fav-a.desktop")});
        }
        const QString service = QStringLiteral("org.kde.ActivityManager");
        const uint pid = QDBusConnection::sessionBus().interface()->servicePid(service);
        QVERIFY(pid > 0);
        ::kill(pid_t(pid), SIGTERM);
        QTRY_VERIFY_WITH_TIMEOUT(!QDBusConnection::sessionBus().interface()->isServiceRegistered(service), 10000);

        auto model = makeModel(); // built while the service is down
        QTRY_VERIFY(!model->enabled());
        QList<QStringList> seenWhenEnabled;
        connect(model.get(), &AppGridFavoritesModel::enabledChanged, this, [&model, &seenWhenEnabled] {
            if (model->enabled()) {
                seenWhenEnabled.append(model->favoriteIds());
            }
        });
        // Activated by a call, as any client brings it up.
        QDBusConnection::sessionBus().call(QDBusMessage::createMethodCall(service,
                                                                          QStringLiteral("/ActivityManager/Activities"),
                                                                          QStringLiteral("org.kde.ActivityManager.Activities"),
                                                                          QStringLiteral("CurrentActivity")));
        QTRY_VERIFY_WITH_TIMEOUT(model->enabled(), 15000);
        QVERIFY(!seenWhenEnabled.isEmpty());
        for (const QStringList &favourites : std::as_const(seenWhenEnabled)) {
            QCOMPARE(favourites, QStringList{QStringLiteral("fav-a.desktop")});
        }
    }

    void addingTwiceLinksOnce()
    {
        auto model = makeModel();
        QTRY_VERIFY(model->enabled());
        model->addFavorite(QStringLiteral("fav-a.desktop"));
        QTRY_COMPARE(model->count(), 1);
        model->addFavorite(QStringLiteral("applications:fav-a.desktop"));
        QTest::qWait(200);
        QCOMPARE(model->count(), 1);
        QCOMPARE(storedLinks(), QStringList{QStringLiteral("applications:fav-a.desktop")});
    }

    // Until stage 3 of #243 the UI links an add and the store links it
    // again, back to back, before KActivities lists either: still one link.
    void twoLinksBackToBackAreOne()
    {
        auto model = makeModel();
        QTRY_VERIFY(model->enabled());
        model->addFavorite(QStringLiteral("applications:fav-a.desktop"));
        model->link(FavoriteKeys(&AppGridFavoritesModel::menuIdOf).of(QStringLiteral("fav-a.desktop")));
        QTRY_COMPARE(model->count(), 1);
        QTest::qWait(300);
        QCOMPARE(model->count(), 1);
        QCOMPARE(storedLinks(), QStringList{QStringLiteral("applications:fav-a.desktop")});
    }

    // A new favourite goes last; setOrder - AppGrid's arrangement mirrored
    // into its own KActivities order, as Kickoff and Kicker keep theirs
    // (#243) - puts them in order, and a restart (a new model on the same
    // client) still has it.
    void setOrderIsKActivitiesOrder()
    {
        auto model = makeModel();
        QTRY_VERIFY(model->enabled());
        model->addFavorite(QStringLiteral("fav-a.desktop"));
        QTRY_COMPARE(model->count(), 1);
        model->addFavorite(QStringLiteral("fav-b.desktop"));
        QTRY_COMPARE(ids(*model), (QStringList{QStringLiteral("fav-a.desktop"), QStringLiteral("fav-b.desktop")}));
        model->addFavorite(QStringLiteral("fav-c.desktop"));
        QTRY_COMPARE(model->count(), 3);
        const QStringList wanted{QStringLiteral("fav-c.desktop"), QStringLiteral("fav-a.desktop"), QStringLiteral("fav-b.desktop")};
        model->setOrder(
            {QStringLiteral("applications:fav-c.desktop"), QStringLiteral("applications:fav-a.desktop"), QStringLiteral("applications:fav-b.desktop")});
        QTRY_COMPARE(ids(*model), wanted);
        model.reset();
        auto again = std::make_unique<AppGridFavoritesModel>();
        again->initForClient(QStringLiteral("appgrid-test-%1").arg(m_client));
        QTRY_VERIFY(again->enabled());
        QTRY_COMPARE(ids(*again), wanted);
    }

    void removeTakesEveryStoredSpelling()
    {
        // Older versions stored one app bare and prefixed; removing it must
        // unlink both, or the favourite never goes away.
        auto model = makeModel();
        QTRY_VERIFY(model->enabled());
        KAStats::ResultModel raw(KAStats::Query(KASTerms::LinkedResources) | KASTerms::Agent({kAgent}) | KASTerms::Activity::global());
        raw.linkToActivity(QUrl(QStringLiteral("fav-a.desktop")), KASTerms::Activity(QStringLiteral(":global")), KASTerms::Agent(kAgent));
        raw.linkToActivity(QUrl(QStringLiteral("applications:fav-a.desktop")), KASTerms::Activity(QStringLiteral(":global")), KASTerms::Agent(kAgent));
        QTRY_COMPARE(storedLinks().size(), 2);
        QTRY_COMPARE(model->count(), 2);

        QSignalSpy removed(model.get(), &AppGridFavoritesModel::favoriteRemoved);
        model->removeFavorite(QStringLiteral("fav-a.desktop"));
        QTRY_VERIFY(storedLinks().isEmpty());
        QCOMPARE(model->count(), 0);
        // Said once, with the bare id the folder layout holds (QA1).
        QCOMPARE(removed.size(), 1);
        QCOMPARE(removed.first().first().toStringList(), QStringList{QStringLiteral("fav-a.desktop")});
    }

    // As FavoritesStore's backend (#243): unlink takes every stored spelling,
    // and says nothing - the store asked, and knows; link links the stored
    // form, once.
    void asTheStoresBackend()
    {
        auto model = makeModel();
        QTRY_VERIFY(model->enabled());
        const FavoriteKeys keys(&AppGridFavoritesModel::menuIdOf);
        model->link(keys.of(QStringLiteral("fav-a.desktop")));
        QTRY_COMPARE(storedLinks(), QStringList{QStringLiteral("applications:fav-a.desktop")});
        KAStats::ResultModel raw(KAStats::Query(KASTerms::LinkedResources) | KASTerms::Agent({kAgent}) | KASTerms::Activity::global());
        raw.linkToActivity(QUrl(QStringLiteral("fav-a.desktop")), KASTerms::Activity(QStringLiteral(":global")), KASTerms::Agent(kAgent));
        QTRY_COMPARE(storedLinks().size(), 2);
        QTRY_COMPARE(model->count(), 2);
        QSignalSpy removed(model.get(), &AppGridFavoritesModel::favoriteRemoved);
        model->unlink(keys.of(QStringLiteral("applications:fav-a.desktop")));
        QTRY_VERIFY(storedLinks().isEmpty());
        QCOMPARE(model->count(), 0);
        QCOMPARE(removed.size(), 0);
    }

    // A .desktop file Kickoff could not make an app of is linked as its raw
    // file URL - under the applications agent, as Kickoff files any
    // .desktop file (agentForUrl); one this branch once linked as a
    // document, under the documents agent. Removed here, each is gone
    // (#243: under the wrong agent, it came back).
    void aDesktopFileLinkGoesUnderEitherAgent()
    {
        auto model = makeModel();
        QTRY_VERIFY(model->enabled());
        const QString path = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/fav-link.desktop");
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("[Desktop Entry]\nType=Link\nName=L\nURL=https://example.org/\n");
        f.close();
        KAStats::ResultModel raw(KAStats::Query(KASTerms::LinkedResources) | KASTerms::Agent({kAgent, kDocumentsAgent}) | KASTerms::Activity::global());
        raw.linkToActivity(QUrl::fromLocalFile(path), KASTerms::Activity(QStringLiteral(":global")), KASTerms::Agent(kAgent));
        QTRY_COMPARE(storedLinks().size(), 1);
        QTRY_COMPARE(model->count(), 1);
        model->removeFavorite(QUrl::fromLocalFile(path).toString());
        QTRY_VERIFY(storedLinks().isEmpty());
        raw.linkToActivity(QUrl::fromLocalFile(path), KASTerms::Activity(QStringLiteral(":global")), KASTerms::Agent(kDocumentsAgent));
        QTRY_COMPARE(storedLinks().size(), 1);
        QTRY_COMPARE(model->count(), 1);
        model->removeFavorite(path);
        QTRY_VERIFY(storedLinks().isEmpty());
        QFile::remove(path);
    }

    // A web link is linked as Kicker links one (agentForUrl): under the
    // documents agent - a URL to a .desktop file on a site too.
    void aWebLinkIsADocument()
    {
        auto model = makeModel();
        QTRY_VERIFY(model->enabled());
        model->addFavorite(QStringLiteral("https://example.org/x.desktop"));
        QTRY_COMPARE(model->count(), 1);
        const auto docs = KAStats::ResultSet(KAStats::Query(KASTerms::LinkedResources) | KASTerms::Agent({kDocumentsAgent}) | KASTerms::Activity::any()
                                             | KASTerms::Type::any());
        QStringList linked;
        for (const auto &r : docs) {
            linked.append(r.resource());
        }
        QCOMPARE(linked, QStringList{QStringLiteral("https://example.org/x.desktop")});
        model->removeFavorite(QStringLiteral("https://example.org/x.desktop"));
        QTRY_VERIFY(storedLinks().isEmpty());
    }

    // The owner's report (#243): a web link was gone after a restart, while
    // Kickoff still had it. It is there, once, and stays.
    void aWebLinkSurvivesARestart()
    {
        const QString link = QStringLiteral("https://example.org/s?k=b%C3%BCrste+soft");
        {
            auto model = makeModel();
            QTRY_VERIFY(model->enabled());
            model->addFavorite(link);
            QTRY_COMPARE(model->count(), 1);
        }
        auto again = makeModel();
        QTRY_VERIFY(again->enabled());
        QTRY_COMPARE(again->count(), 1);
        QTest::qWait(500);
        QCOMPARE(again->count(), 1);
        again->removeFavorite(link);
        QTRY_VERIFY(storedLinks().isEmpty());
    }

    // KAStats' ResultModel loads its rows a batch at a time, the rest on
    // fetchMore(), which only a view calls: the favourites model must have
    // every one, however many - the owner has 70, and the newest, last in
    // the order, were not shown after a restart (#243).
    void everyFavouriteHoweverMany()
    {
        const int many = 90; // storedLinks() counts up to 100
        KAStats::ResultModel raw(KAStats::Query(KASTerms::LinkedResources) | KASTerms::Agent({kDocumentsAgent}) | KASTerms::Activity::global());
        for (int i = 0; i < many; ++i) {
            raw.linkToActivity(QUrl(QStringLiteral("https://example.org/%1").arg(i)),
                               KASTerms::Activity(QStringLiteral(":global")),
                               KASTerms::Agent(kDocumentsAgent));
        }
        QTRY_COMPARE_WITH_TIMEOUT(storedLinks().size(), many, 20000);
        auto model = makeModel(); // a launcher started now
        QTRY_VERIFY(model->enabled());
        QTRY_COMPARE_WITH_TIMEOUT(model->count(), many, 10000);
        QCOMPARE(model->favoriteIds().size(), many);
        for (const QString &resource : storedLinks()) {
            model->removeFavorite(resource);
        }
        QTRY_VERIFY_WITH_TIMEOUT(storedLinks().isEmpty(), 20000);
    }

    // Pinned through the store (the one way QML changes favourites, #243):
    // the KActivities model, its backend, writes the links.
    void pinnedThroughTheStore()
    {
        KActivities::Consumer consumer;
        QTRY_COMPARE(consumer.serviceStatus(), KActivities::Consumer::Running);
        const QString current = consumer.currentActivity();
        QTRY_VERIFY(!current.isEmpty());
        auto model = makeModel();
        QTRY_VERIFY(model->enabled());
        FavoritesStore store(model.get());
        store.setMenuIdResolver(&AppGridFavoritesModel::menuIdOf);
        model->addFavorite(QStringLiteral("fav-a.desktop"));
        QTRY_COMPARE(model->count(), 1);
        store.setMembers(model->favoriteIds());
        store.pinToActivities(store.keyOf(QStringLiteral("fav-a.desktop")), {current});
        QTRY_COMPARE(model->linkedActivitiesFor(QStringLiteral("fav-a.desktop")), QStringList{current});
        store.pinToActivities(store.keyOf(QStringLiteral("fav-a.desktop")), {});
        QTRY_COMPARE(model->linkedActivitiesFor(QStringLiteral("fav-a.desktop")), QStringList());
        // An app no favourite yet, pinned to this activity: one now.
        store.pinToActivities(store.keyOf(QStringLiteral("fav-b.desktop")), {current});
        QTRY_COMPARE(model->count(), 2);
        QTRY_COMPARE(model->linkedActivitiesFor(QStringLiteral("fav-b.desktop")), QStringList{current});
    }

    // #214: shortcuts Wine, Lutris or Steam make live in a subdirectory of
    // the applications directory, often with a space in the name; the
    // favourite must survive a restart (a new model on the same client).
    void appInASubdirectorySurvivesARestart()
    {
        QVERIFY(QDir().mkpath(m_applications + QStringLiteral("/wine/Programs")));
        writeApp(QStringLiteral("wine/Programs/Fav Wine.desktop"));
        // As the menu lists it: the path below applications/, dashes for slashes.
        KService::Ptr service;
        QTRY_VERIFY_WITH_TIMEOUT((KSycoca::self()->ensureCacheValid(), service = KService::serviceByMenuId(QStringLiteral("wine-Programs-Fav Wine.desktop")))
                                     != nullptr,
                                 10000);

        const QString client = QStringLiteral("appgrid-test-restart");
        {
            AppGridFavoritesModel model;
            model.initForClient(client);
            QTRY_VERIFY(model.enabled());
            model.addFavorite(service->storageId());
            QTRY_COMPARE(model.count(), 1);
        }
        AppGridFavoritesModel restarted;
        restarted.initForClient(client);
        QTRY_VERIFY(restarted.enabled());
        QTest::qWait(500);
        QCOMPARE(restarted.favoriteIds(), QStringList{QStringLiteral("wine-Programs-Fav Wine.desktop")});
    }

    void uninstalledAppIsHiddenNotUnlinked()
    {
        auto model = makeModel();
        QTRY_VERIFY(model->enabled());
        model->addFavorite(QStringLiteral("fav-gone.desktop"));
        QTRY_COMPARE(model->count(), 1);

        QTest::qWait(1100); // KSycoca compares directory times to the second
        QVERIFY(QFile::remove(m_applications + QStringLiteral("/fav-gone.desktop")));
        QTRY_VERIFY(!installed(QStringLiteral("fav-gone.desktop")));
        QTRY_COMPARE(model->count(), 0);
        // The link stays: reinstalling the app brings the favourite back.
        QCOMPARE(storedLinks(), QStringList{QStringLiteral("applications:fav-gone.desktop")});

        QTest::qWait(1100);
        writeApp(QStringLiteral("fav-gone.desktop"));
        QTRY_VERIFY(installed(QStringLiteral("fav-gone.desktop")));
        QTRY_COMPARE(model->count(), 1);
    }

    void pinToAnotherActivityAndBack()
    {
        KActivities::Consumer consumer;
        QTRY_COMPARE(consumer.serviceStatus(), KActivities::Consumer::Running);
        const QString current = consumer.currentActivity();
        QString other;
        for (const QString &id : consumer.activities()) {
            if (id != current) {
                other = id;
            }
        }
        if (other.isEmpty()) {
            KActivities::Controller controller;
            controller.addActivity(QStringLiteral("AppGrid test"));
            QTRY_COMPARE(consumer.activities().size(), 2);
            for (const QString &id : consumer.activities()) {
                if (id != current) {
                    other = id;
                }
            }
        }
        QVERIFY(!other.isEmpty());

        auto model = makeModel();
        QTRY_VERIFY(model->enabled());
        // The submenu lists both activities, each with its name (ActivityNames,
        // review 2026-12-14, R2-DS (C)).
        QTRY_COMPARE(model->activities().size(), 2);
        for (const QVariant &activity : model->activities()) {
            QVERIFY(!activity.toMap().value(QStringLiteral("id")).toString().isEmpty());
            QVERIFY(activity.toMap().contains(QStringLiteral("name")));
        }
        model->addFavorite(QStringLiteral("fav-a.desktop"));
        QTRY_COMPARE(model->count(), 1);
        QCOMPARE(model->linkedActivitiesFor(QStringLiteral("fav-a.desktop")), QStringList());

        // Pinned elsewhere only: it leaves this activity's view. The global
        // link it had is gone - unlinkEverywhere() removed it; a global link
        // would read back as "every activity", an empty list (review
        // 2026-12-14, C4-DS).
        model->setLinkedActivities(QStringLiteral("fav-a.desktop"), {other});
        QCOMPARE(model->count(), 0);
        QTRY_COMPARE(model->linkedActivitiesFor(QStringLiteral("fav-a.desktop")), QStringList{other});
        auto freshView = makeModel();
        QTRY_VERIFY(freshView->enabled());
        QTest::qWait(200);
        QCOMPARE(freshView->count(), 0);

        // Back to every activity: one global link, shown again.
        model->setLinkedActivities(QStringLiteral("fav-a.desktop"), {});
        QTRY_COMPARE(model->count(), 1);
        QTRY_COMPARE(model->linkedActivitiesFor(QStringLiteral("fav-a.desktop")), QStringList());
        // Pinned to this activity from another launcher: the row stays in both,
        // nothing moves - the second model must still read the new links, not
        // a lookup it made before (review 2026-12-13, C4-DS).
        auto otherLauncher = makeModel();
        QTRY_COMPARE(otherLauncher->count(), 1);
        QCOMPARE(otherLauncher->linkedActivitiesFor(QStringLiteral("fav-a.desktop")), QStringList());
        model->setLinkedActivities(QStringLiteral("fav-a.desktop"), {current});
        QTRY_COMPARE(otherLauncher->linkedActivitiesFor(QStringLiteral("fav-a.desktop")), QStringList{current});
        QCOMPARE(otherLauncher->count(), 1);
    }
};

QTEST_GUILESS_MAIN(TestFavoritesModel)
#include "test_favoritesmodel.moc"
