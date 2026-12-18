/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "appgridfavoritesmodel.h"

#include "appactionid.h"

#include "kastatsresources.h"

#include "activitynames.h"

#include "documentinfo.h"

#include "appresolver.h"
#include "appurl.h"
#include "favoriteid.h"

#include <KSycoca>

#include <PlasmaActivities/Consumer>
#include <PlasmaActivities/Stats/Query>
#include <PlasmaActivities/Stats/ResultModel>
#include <PlasmaActivities/Stats/ResultSet>
#include <PlasmaActivities/Stats/ResultWatcher>
#include <PlasmaActivities/Stats/Terms>

#include <QDir>
#include <QTimer>

#include <algorithm>
#include <memory>
#include <utility>

namespace KAStats = KActivities::Stats;
namespace KASTerms = KActivities::Stats::Terms;

namespace
{

// The shared favourites agents — the same Kicker/Kickoff link to, so AppGrid
// reads and writes one cross-launcher set. Apps go under one, files/images under
// the other; both are read so every favourite type shows.
const QString kAgentApplications = QStringLiteral("org.kde.plasma.favorites.applications");
const QString kAgentDocuments = QStringLiteral("org.kde.plasma.favorites.documents");

// Activity selectors for link/unlink: a favourite is global (shows in every
// activity); removing clears it from any activity it was linked to.
const QString kActivityGlobal = QStringLiteral(":global");

// Favourites are a small, hand-curated set; the cap only guards against a
// runaway store. Well above any real favourites list.
constexpr int kFavoritesLimit = 1000;

// Which favourites agent a resource is linked under, as Kicker and Kickoff
// choose it (agentForUrl): documents for files and URLs, applications for
// everything else - a .desktop file included, wherever it lies (#243).
bool isDesktopFile(const QString &resource)
{
    // A local one: a remote URL to a .desktop file is a document there too.
    const bool local = resource.startsWith(QLatin1Char('/')) || resource.startsWith(QLatin1String("file:"));
    return local && resource.endsWith(QLatin1String(".desktop"));
}
QString agentForResource(const QString &resource)
{
    return FavoriteId::isDocument(resource) && !isDesktopFile(resource) ? kAgentDocuments : kAgentApplications;
}
}

AppGridFavoritesModel::AppGridFavoritesModel(QObject *parent)
    : FilterProxyModel(parent)
    , m_consumer(new KActivities::Consumer(this))
    , m_activityNames(new ActivityNames(m_consumer, this))
{
    // Coalesce the burst of watcher signals one external change emits (an unlink
    // fires resultUnlinked twice) into a single rebuild.
    m_reloadTimer = new QTimer(this);
    m_reloadTimer->setSingleShot(true);
    m_reloadTimer->setInterval(0);
    connect(m_reloadTimer, &QTimer::timeout, this, [this] {
        if (!m_clientId.isEmpty()) {
            initForClient(m_clientId);
        }
    });

    connect(m_consumer, &KActivities::Consumer::serviceStatusChanged, this, [this] {
        Q_EMIT enabledChanged();
        // kactivitymanagerd came up after the model was built — rebuild so the
        // query actually returns the stored favourites (Kicker re-inits here too).
        if (m_consumer->serviceStatus() == KActivities::Consumer::Running && !m_clientId.isEmpty()) {
            initForClient(m_clientId);
        }
    });

    // The query re-resolves for the new activity on a switch; drop the optimistic
    // hides made for the previous activity's view so a favourite pinned to the
    // activity we just entered shows up again.
    connect(m_consumer, &KActivities::Consumer::currentActivityChanged, this, [this] {
        if (!m_pendingRemovals.isEmpty()) {
            m_pendingRemovals.clear();
            refilter();
        }
    });

    // A document favourite's file learnt as gone (or back), or its type: re-run
    // the filter and redraw (DocumentInfo answers off the GUI thread).
    connect(DocumentInfo::instance(), &DocumentInfo::changed, this, [this] {
        refilter();
        if (rowCount() > 0) {
            Q_EMIT dataChanged(index(0, 0), index(rowCount() - 1, 0), {Qt::DisplayRole, Qt::DecorationRole});
        }
    });

    // An app installed or removed at runtime flips a favourite's validity; re-run
    // the filter so an uninstalled one drops (and a reinstalled one returns).
    connect(KSycoca::self(), &KSycoca::databaseChanged, this, &AppGridFavoritesModel::refilter);

    // The proxy's own row signals already fold in filtering, so count tracks the
    // visible favourites, not the raw store.
    connect(this, &QAbstractItemModel::rowsInserted, this, &AppGridFavoritesModel::countChanged);
    connect(this, &QAbstractItemModel::rowsRemoved, this, &AppGridFavoritesModel::countChanged);
    connect(this, &QAbstractItemModel::modelReset, this, &AppGridFavoritesModel::countChanged);

    // Any change of the shown rows, or of what an id resolves to, rebuilds
    // isFavorite()'s set on its next use.
    const auto dropShownIds = [this] {
        m_shownIdsValid = false;
    };
    connect(this, &QAbstractItemModel::rowsInserted, this, dropShownIds);
    connect(this, &QAbstractItemModel::rowsRemoved, this, dropShownIds);
    connect(this, &QAbstractItemModel::rowsMoved, this, dropShownIds);
    connect(this, &QAbstractItemModel::modelReset, this, dropShownIds);
    connect(this, &QAbstractItemModel::layoutChanged, this, dropShownIds);
    connect(this, &QAbstractItemModel::dataChanged, this, dropShownIds);
    connect(KSycoca::self(), &KSycoca::databaseChanged, this, dropShownIds);
}

AppGridFavoritesModel::~AppGridFavoritesModel() = default;

int AppGridFavoritesModel::count() const
{
    return rowCount();
}

bool AppGridFavoritesModel::enabled() const
{
    return m_consumer->serviceStatus() == KActivities::Consumer::Running;
}

void AppGridFavoritesModel::initForClient(const QString &clientId)
{
    m_clientId = clientId;
    if (clientId.isEmpty()) {
        return;
    }

    // LinkedResources (favourites), the applications agent, current + global
    // activity (a global favourite shows in every activity) — the same scope
    // KAStatsFavoritesModel reads. Ordering is the ResultModel's own, keyed by
    // the client id.
    const auto query = KAStats::Query(KASTerms::LinkedResources) | KASTerms::Agent({kAgentApplications, kAgentDocuments}) | KASTerms::Type::any()
        | KASTerms::Activity::current() | KASTerms::Activity::global() | KASTerms::Limit(kFavoritesLimit);

    auto *model = new KAStats::ResultModel(query, clientId, this);
    setSourceModel(model);
    if (m_results) {
        m_results->deleteLater();
    }
    m_results = model;
    m_pendingRemovals.clear();
    // Every favourite, not the first batch: KAStats' ResultModel loads its
    // rows a batch (50) at a time and the rest on fetchMore(), which only a
    // view calls - the favourites past 50, the newest among them, were not
    // there after a restart, while Kickoff's list fetched them (#243).
    // Queued, never from inside the model's own insert - and with the model
    // as the context, so a call still queued when initForClient replaces
    // it is dropped with it.
    const auto fetchAll = [model]() {
        KAStatsResources::fetchAll(model);
    };
    fetchAll();
    connect(model, &QAbstractItemModel::modelReset, model, fetchAll, Qt::QueuedConnection);
    connect(model, &QAbstractItemModel::rowsInserted, model, fetchAll, Qt::QueuedConnection);

    // Cross-process favourite sync: the ResultModel reflects a *link* (a favourite
    // added elsewhere shows up), but not an *unlink* — it keeps the row. So watch
    // the same query and mirror unlink/link into the hidden set ourselves. This is
    // what propagates a removal in one launcher variant to the other (and back).
    if (m_watcher) {
        m_watcher->deleteLater();
    }
    m_watcher = new KAStats::ResultWatcher(query, this);
    // A favourite unlinked in another launcher: KActivities' ResultModel keeps the
    // row (it doesn't drop on unlink), so rebuild from a fresh query — that query
    // reflects the unlink. We can't just hide the row by name: KActivities emits
    // the unlink resource WITHOUT the "applications:" scheme the model keys on, so
    // a string match would never hit. Coalesced via m_reloadTimer.
    connect(m_watcher, &KAStats::ResultWatcher::resultUnlinked, m_reloadTimer, qOverload<>(&QTimer::start));
    // Deliberately NOT wiring resultsInvalidated → rebuild. A setResultPosition()
    // write (addFavorite; a live reorder used to write one per cell-crossing during
    // a drag) trips that broad "reload everything" broadcast. Rebuilding on it
    // meant a full initForClient() (new ResultModel + setSourceModel reset + a
    // fresh kactivitymanagerd query) fired mid-drag, per move — recycling the
    // dragged delegate and flooding the daemon until the whole panel froze hard
    // enough to need a reboot (#200). A reorder is not a structural change:
    // ResultModel reorders itself in place, so there is nothing to rebuild. Real
    // link/unlink still propagate via resultUnlinked above plus the ResultModel's
    // own live link reflection; the rare bulk-invalidate refresh is given up in
    // exchange (currentActivityChanged and KSycoca::databaseChanged still rebuild).

    // When a row genuinely leaves the source (the unlink finally propagated, or an
    // external change), drop any matching optimistic-removal entry so the set stays
    // bounded and a later re-link isn't wrongly hidden.
    connect(model, &QAbstractItemModel::rowsAboutToBeRemoved, this, [this, model](const QModelIndex &parent, int first, int last) {
        for (int row = first; row <= last; ++row) {
            m_pendingRemovals.remove(model->index(row, 0, parent).data(KAStats::ResultModel::ResourceRole).toString());
        }
    });
    Q_EMIT countChanged();
}

bool AppGridFavoritesModel::filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const
{
    const QString resource = resourceForSourceRow(sourceRow, sourceParent);
    // Just-removed favourite, hidden until the async unlink propagates (the
    // ResultModel may not drop the row itself — see m_pendingRemovals).
    if (m_pendingRemovals.contains(resource)) {
        return false;
    }
    // Drop dead favourites — an uninstalled app or a deleted file. Non-destructive:
    // the KActivities link stays, so reinstalling the app or restoring the file
    // brings the favourite back, matching Kicker, which also hides rather than unlinks.
    return AppResolver::resolve(resource).isValid();
}

QStringList AppGridFavoritesModel::favoriteIds() const
{
    QStringList stored;
    stored.reserve(rowCount());
    for (int row = 0, rows = rowCount(); row < rows; ++row) {
        stored.append(resourceAt(index(row, 0)));
    }
    return FavoriteId::plainIds(stored);
}

QString AppGridFavoritesModel::resourceForSourceRow(int sourceRow, const QModelIndex &sourceParent) const
{
    if (!sourceModel()) {
        return {};
    }
    return sourceModel()->index(sourceRow, 0, sourceParent).data(KAStats::ResultModel::ResourceRole).toString();
}

QString AppGridFavoritesModel::resourceAt(const QModelIndex &index) const
{
    return QSortFilterProxyModel::data(index, KAStats::ResultModel::ResourceRole).toString();
}

void AppGridFavoritesModel::recheckFiles()
{
    // The file favourites only - not every file DocumentInfo ever saw
    // (review 2026-12-18): a stat each. All KActivities lists, the hidden
    // ones too: a file gone is hidden, and must be asked about to come back.
    QList<QUrl> files;
    for (int row = 0, rows = sourceModel() ? sourceModel()->rowCount() : 0; row < rows; ++row) {
        const QString id = AppUrl::stripScheme(resourceForSourceRow(row, {}));
        if (FavoriteId::isNoApp(id)) {
            files.append(FavoriteId::documentUrl(AppActionId::parse(id).storageId));
        }
    }
    DocumentInfo::instance()->revalidate(files);
}

QString AppGridFavoritesModel::menuIdOf(const QString &storageId)
{
    const KService::Ptr service = AppResolver::serviceOf(storageId);
    return service ? service->menuId() : QString();
}

QString AppGridFavoritesModel::storeId(const QString &id)
{
    return FavoriteId::normalized(id, menuIdOf);
}

QVariant AppGridFavoritesModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || !sourceModel()) {
        return {};
    }

    if (role == FavoriteIdRole) {
        return resourceAt(index);
    }
    if (role != Qt::DisplayRole && role != Qt::DecorationRole) {
        return QSortFilterProxyModel::data(index, role);
    }

    const AppResolver::Target resolved = AppResolver::resolve(resourceAt(index));
    if (!resolved.isValid()) {
        return role == Qt::DisplayRole ? resourceAt(index) : QString();
    }
    return role == Qt::DisplayRole ? resolved.name : resolved.icon;
}

QHash<int, QByteArray> AppGridFavoritesModel::roleNames() const
{
    QHash<int, QByteArray> roles = QSortFilterProxyModel::roleNames();
    roles.insert(FavoriteIdRole, QByteArrayLiteral("favoriteId"));
    roles.insert(Qt::DisplayRole, QByteArrayLiteral("display"));
    roles.insert(Qt::DecorationRole, QByteArrayLiteral("decoration"));
    return roles;
}

bool AppGridFavoritesModel::isFavorite(const QString &id) const
{
    const QString target = storeId(id);
    if (target.isEmpty()) {
        return false;
    }
    // Compare stored forms: an older entry may be stored in another spelling.
    if (!m_shownIdsValid) {
        m_shownIds.clear();
        for (int row = 0, rows = rowCount(); row < rows; ++row) {
            m_shownIds.insert(storeId(data(index(row, 0), FavoriteIdRole).toString()));
        }
        m_shownIdsValid = true;
    }
    return m_shownIds.contains(target);
}

QStringList AppGridFavoritesModel::storedVariants(const QString &id) const
{
    QStringList stored;
    if (sourceModel()) {
        for (int row = 0, rows = sourceModel()->rowCount(); row < rows; ++row) {
            stored.append(resourceForSourceRow(row, {}));
        }
    }
    return FavoriteId::variantsOf(stored, id, menuIdOf);
}

void AppGridFavoritesModel::addFavorite(const QString &id)
{
    if (!m_results) {
        return;
    }
    const QString resource = storeId(id);
    if (resource.isEmpty()) {
        return;
    }
    // Re-adding something just optimistically removed: un-hide it. Any other
    // stored variant means it is already a favourite (maybe in an older
    // spelling): don't link a duplicate.
    bool alreadyStored = false;
    const QStringList variants = storedVariants(id);
    for (const QString &variant : variants) {
        if (m_pendingRemovals.contains(variant)) {
            setResourceHidden(variant, false);
        } else {
            alreadyStored = true;
        }
    }
    setResourceHidden(resource, false);
    if (alreadyStored) {
        return;
    }
    // linkToActivity is asynchronous; place the row once it surfaces - always:
    // the store puts an unplaced new link first, so -1 must place it last.
    // Watch the model the link targets (not the member, which initForClient may
    // swap) and act only on the batch that actually carries this resource, then
    // disconnect - so racing adds don't each fire on the first insert.
    auto *model = m_results;
    const int position = model->rowCount();
    const auto connection = std::make_shared<QMetaObject::Connection>();
    *connection = connect(model, &QAbstractItemModel::rowsInserted, this, [model, resource, position, connection](const QModelIndex &, int first, int last) {
        for (int row = first; row <= last; ++row) {
            if (model->index(row, 0).data(KAStats::ResultModel::ResourceRole).toString() == resource) {
                model->setResultPosition(resource, position);
                QObject::disconnect(*connection);
                return;
            }
        }
    });
    m_results->linkToActivity(FavoriteId::documentUrl(resource), KASTerms::Activity(kActivityGlobal), KASTerms::Agent(agentForResource(resource)));
}

QVariantList AppGridFavoritesModel::activities() const
{
    return m_activityNames->list();
}

void AppGridFavoritesModel::setResourceHidden(const QString &resource, bool hidden)
{
    bool changed = false;
    if (hidden) {
        if (!m_pendingRemovals.contains(resource)) {
            m_pendingRemovals.insert(resource);
            changed = true;
        }
    } else {
        changed = m_pendingRemovals.remove(resource);
    }
    if (changed) {
        refilter();
    }
}

QStringList AppGridFavoritesModel::linkedActivitiesFor(const QString &id) const
{
    const QString resource = storeId(id);
    if (resource.isEmpty()) {
        return {};
    }
    // Look at every stored variant: an older spelling may hold the links.
    QStringList variants = storedVariants(id);
    if (variants.isEmpty()) {
        variants.append(resource);
    }
    // One query per agent, over every activity: each result says which
    // activities it is linked to. (Asking per activity and variant ran up to
    // (activities + 1) x variants queries on the GUI thread on the first menu
    // open per app - review 2026-12-13, C3-DS.) Not cached: it runs once per
    // menu open, and a link changed in another launcher moves no row here, so
    // a cache had nothing to clear it (C4-DS).
    QSet<QString> agents;
    for (const QString &variant : std::as_const(variants)) {
        agents.insert(agentForResource(variant));
    }
    QSet<QString> linkedTo;
    for (const QString &agent : std::as_const(agents)) {
        const auto results = KAStats::ResultSet(KAStats::Query(KASTerms::LinkedResources) | KASTerms::Agent({agent}) | KASTerms::Activity::any()
                                                | KASTerms::Type::any() | KASTerms::Limit(kFavoritesLimit));
        for (const auto &result : results) {
            if (variants.contains(result.resource())) {
                const QStringList linkedHere = result.linkedActivities();
                linkedTo.unite(QSet<QString>(linkedHere.cbegin(), linkedHere.cend()));
            }
        }
    }
    QStringList linked;
    // A global link means "every activity"; report that as an empty list (the
    // contract setLinkedActivities() takes) so callers never handle the sentinel.
    if (!linkedTo.contains(kActivityGlobal)) {
        for (const QString &activity : m_consumer->activities()) {
            if (linkedTo.contains(activity)) {
                linked.append(activity);
            }
        }
    }
    return linked;
}

void AppGridFavoritesModel::setLinkedActivities(const QString &id, const QStringList &activityIds)
{
    if (!m_results) {
        return;
    }
    const QString resource = storeId(id);
    if (resource.isEmpty()) {
        return;
    }
    const QUrl url = FavoriteId::documentUrl(resource);
    const auto agent = KASTerms::Agent({agentForResource(resource)});
    // Replace the whole link set: clear every link of every stored variant
    // (older spellings are folded into the canonical one here), then re-link
    // the canonical form to the target. An empty set means "all activities" →
    // a single global link.
    const QStringList variants = storedVariants(id);
    for (const QString &variant : variants) {
        if (variant != resource) {
            unlinkEverywhere(variant);
            setResourceHidden(variant, true);
        }
    }
    unlinkEverywhere(resource);
    if (activityIds.isEmpty()) {
        m_results->linkToActivity(url, KASTerms::Activity(kActivityGlobal), agent);
    } else {
        for (const QString &activity : activityIds) {
            m_results->linkToActivity(url, KASTerms::Activity(activity), agent);
        }
    }
    // The favourite still covers this view when it's global or pinned to the
    // current activity; otherwise it left, so hide it ahead of the async drop.
    const bool stillVisible = activityIds.isEmpty() || activityIds.contains(m_consumer->currentActivity());
    setResourceHidden(resource, !stillVisible);
}

void AppGridFavoritesModel::removeFavorite(const QString &id)
{
    unlinkAllVariants(id);
}

void AppGridFavoritesModel::setOrder(const QStringList &storedIds)
{
    if (!m_results) {
        return;
    }
    int position = 0;
    for (const QString &id : storedIds) {
        const QString resource = storeId(id);
        int row = -1;
        for (int r = 0; r < m_results->rowCount(); ++r) {
            if (m_results->index(r, 0).data(KAStats::ResultModel::ResourceRole).toString() == resource) {
                row = r;
                break;
            }
        }
        if (row < 0) {
            continue; // not listed (yet): nothing to place
        }
        if (row != position) {
            m_results->setResultPosition(resource, position);
        }
        ++position;
    }
}

void AppGridFavoritesModel::link(const FavoriteKey &key)
{
    addFavorite(key.stored());
}

void AppGridFavoritesModel::unlink(const FavoriteKey &key)
{
    unlinkAllVariants(key.stored());
}

void AppGridFavoritesModel::pinToActivities(const FavoriteKey &key, const QStringList &activityIds)
{
    setLinkedActivities(key.stored(), activityIds);
}

void AppGridFavoritesModel::unlinkAllVariants(const QString &id)
{
    if (!m_results) {
        return;
    }
    const QString resource = storeId(id);
    if (resource.isEmpty()) {
        return;
    }
    // Remove every stored variant: an older version may have stored the same
    // app bare and prefixed, and unlinking only the canonical form left the
    // other one behind, so the favourite never went away.
    QStringList variants = storedVariants(id);
    if (!variants.contains(resource)) {
        variants.append(resource);
    }
    for (const QString &variant : std::as_const(variants)) {
        unlinkEverywhere(variant);
        // Hide it now; the ResultModel doesn't drop the row synchronously.
        setResourceHidden(variant, true);
    }
}

void AppGridFavoritesModel::unlinkEverywhere(const QString &resource)
{
    // The global link and every activity's, each by name, so
    // kactivitymanagerd broadcasts every unlink the other launchers pick up.
    // The one spelling of "unlink" here (review 2026-12-14, R2-GLM (C):
    // setLinkedActivities said ":any", removeFavorite this).
    const QUrl url = FavoriteId::documentUrl(resource);
    QStringList agents{agentForResource(resource)};
    // A .desktop file this branch once linked as a document (#243, before
    // it followed Kickoff's agent): under that agent too.
    if (FavoriteId::isDocument(resource) && isDesktopFile(resource)) {
        agents.append(kAgentDocuments);
    }
    for (const QString &name : std::as_const(agents)) {
        const auto agent = KASTerms::Agent(name);
        m_results->unlinkFromActivity(url, KASTerms::Activity(kActivityGlobal), agent);
        for (const QString &activity : m_consumer->activities()) {
            m_results->unlinkFromActivity(url, KASTerms::Activity(activity), agent);
        }
    }
}
