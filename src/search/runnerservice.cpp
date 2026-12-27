/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "search/runnerservice.h"

#include "common/memorytrim.h"

#include "search/runnerresults.h"

#include <KConfigGroup>
#include <KRunner/AbstractRunner>
#include <KRunner/QueryMatch>
#include <KRunner/ResultsModel>
#include <QUrl>

RunnerService::RunnerService(QObject *parent)
    : QObject(parent)
{
    m_queryDebounce.setSingleShot(true);
    m_queryDebounce.setInterval(QueryDebounceMs);
    connect(&m_queryDebounce, &QTimer::timeout, this, [this] {
        applyQuery();
        Q_EMIT busyChanged();
    });
    m_release.setSingleShot(true);
    m_release.setInterval(ReleaseAfterMs);
    // Not while a search shows its results: their rows would go with them,
    // the text still in the field. Once it is cleared (as the launcher's
    // close does), the next timeout lets them go.
    connect(&m_release, &QTimer::timeout, this, [this] {
        if (searching()) {
            m_release.start();
        } else {
            release();
        }
    });
}

void RunnerService::setQuery(const QString &text, bool isCommand)
{
    m_queryText = text;
    m_queryIsCommand = isCommand;
    if (!searching()) {
        m_queryDebounce.stop();
        applyQuery();
        // A query the debounce held made it busy: no longer, and said so
        // (review 2026-12-27, R2-GLM).
        Q_EMIT busyChanged();
        return;
    }
    // Leading edge: KRunner idle (or not made yet), so this query goes now;
    // later keystrokes ride the trailing debounce.
    if (!m_results || m_results->queryString().isEmpty()) {
        m_queryDebounce.stop();
        applyQuery();
    } else {
        m_queryDebounce.start();
    }
    Q_EMIT busyChanged();
}

void RunnerService::flush()
{
    if (m_queryDebounce.isActive()) {
        m_queryDebounce.stop();
        applyQuery();
        Q_EMIT busyChanged();
    }
}

void RunnerService::setEnabled(bool enabled)
{
    if (m_enabled == enabled) {
        return;
    }
    m_enabled = enabled;
    m_queryDebounce.stop();
    if (enabled) {
        applyQuery();
    } else {
        release();
    }
}

void RunnerService::setReleaseAfter(int ms)
{
    m_release.setInterval(ms);
}

void RunnerService::setAllowedRunners(const QStringList &ids)
{
    m_allowedRunners = ids;
    if (m_results) {
        m_results->runnerManager()->setAllowedRunners(m_allowedRunners);
    }
}

bool RunnerService::searching() const
{
    return m_enabled && !m_queryIsCommand && !m_queryText.trimmed().isEmpty();
}

void RunnerService::applyQuery()
{
    if (searching()) {
        results()->setQueryString(m_queryText);
    } else if (m_results) {
        m_results->setQueryString(QString());
    }
    // A minute after the last query, whatever it was: the runners go.
    if (m_results) {
        m_release.start();
    }
}

KRunner::ResultsModel *RunnerService::results()
{
    if (!m_results) {
        m_results = new KRunner::ResultsModel(this);
        if (!m_allowedRunners.isEmpty()) {
            m_results->runnerManager()->setAllowedRunners(m_allowedRunners);
        }
        // A runner that wants its answer in the field (the calculator, in
        // its run()) asks KRunner for it: no list of runner ids here
        // (review 2026-12-14, B2-GLM).
        connect(m_results, &KRunner::ResultsModel::queryStringChangeRequested, this, &RunnerService::queryStringChangeRequested);
        connect(m_results, &KRunner::ResultsModel::queryingChanged, this, &RunnerService::busyChanged);
        // Order runner results by the user's configured plugin arrangement
        // (krunnerrc [Plugins][Favorites]), the same way KRunner/Kickoff do,
        // and keep it in sync when that config changes (#180) - watched
        // only while there are results (review 2026-12-20, R7). The
        // watcher reparses the shared config before emitting, so re-reading
        // it picks up the change.
        m_krunnerConfig = KSharedConfig::openConfig(QStringLiteral("krunnerrc"));
        m_krunnerWatcher = KConfigWatcher::create(m_krunnerConfig);
        connect(m_krunnerWatcher.data(), &KConfigWatcher::configChanged, this, [this](const KConfigGroup &, const QByteArrayList &) {
            applyRunnerFavorites();
        });
        applyRunnerFavorites();
        m_filterModel.setSourceModel(m_results);
    }
    return m_results;
}

void RunnerService::release()
{
    m_release.stop();
    if (!m_results) {
        return;
    }
    m_filterModel.setSourceModel(nullptr);
    m_krunnerWatcher.reset();
    m_krunnerConfig.reset();
    // Its runner manager and every runner it loaded with it - later, not
    // here: this may run from within one of its own signals. Gone, their
    // memory goes back to the system: the trim after the window hid ran
    // long before (MemoryTrim).
    connect(m_results, &QObject::destroyed, this, &MemoryTrim::now);
    m_results->deleteLater();
    m_results = nullptr;
    Q_EMIT busyChanged();
}

bool RunnerService::busy() const
{
    // A query the debounce holds is one on its way: "No results" flashed
    // in between (review 2026-12-22, B4).
    return m_results && (m_queryDebounce.isActive() || m_results->querying());
}

void RunnerService::setAppModel(AppFilterModel *apps)
{
    m_filterModel.setAppModel(apps);
}

KRunner::ResultsModel *RunnerService::resultsModel() const
{
    return m_results;
}

RunnerFilterModel *RunnerService::filterModel()
{
    return &m_filterModel;
}

void RunnerService::applyRunnerFavorites()
{
    if (!m_results) {
        return;
    }
    m_results->setFavoriteIds(RunnerResults::readRunnerFavorites(m_krunnerConfig));
}

QModelIndex RunnerService::sourceIndex(int row) const
{
    if (row < 0 || row >= m_filterModel.rowCount()) {
        return {};
    }
    return m_filterModel.mapToSource(m_filterModel.index(row, 0));
}

bool RunnerService::run(int row)
{
    const auto index = sourceIndex(row);
    return index.isValid() && m_results && m_results->run(index);
}

bool RunnerService::runAction(int row, int actionIndex)
{
    const auto index = sourceIndex(row);
    return index.isValid() && m_results && m_results->runAction(index, actionIndex);
}

QString RunnerService::favoriteId(int row) const
{
    const auto index = sourceIndex(row);
    if (!index.isValid() || !m_results) {
        return {};
    }
    const auto match = m_results->getQueryMatch(index);
    return favoriteIdFor(match.data(), match.urls());
}

QString RunnerService::favoriteIdFor(const QVariant &data, const QList<QUrl> &urls)
{
    // The services runner puts the canonical id in data(): "applications:<id>" for
    // an app, "applications:<id>?action=<name>" for a jump-list action. Favourite
    // it directly — for an action the query rides along, and the model stores it
    // verbatim instead of collapsing it to the bare app the way Kicker does (#64).
    const QUrl dataUrl = data.toUrl();
    if (dataUrl.scheme() == QLatin1String("applications")) {
        return dataUrl.toString();
    }

    // Other runners: a local file/image result (baloo, places). A .desktop URL is
    // an app (the data() path above, or the app model), not a document; remote
    // URLs aren't wired through the UI.
    for (const QUrl &url : urls) {
        if (url.isLocalFile() && !url.path().endsWith(QLatin1String(".desktop"))) {
            return url.toString();
        }
    }
    return {};
}
