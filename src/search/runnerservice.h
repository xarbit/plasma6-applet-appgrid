/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "search/runnerfiltermodel.h"

#include <KConfigWatcher>
#include <KSharedConfig>
#include <QObject>
#include <QTimer>
#include <QUrl>
#include <QVariant>

namespace KRunner
{
class ResultsModel;
}

class AppFilterModel;

/**
 * @brief KRunner search for the launcher: the results, and running them.
 *
 * Owns the KRunner results model (ordered by the user's krunnerrc plugin
 * arrangement, like KRunner and Kickoff) and the filter that drops results
 * the app grid already shows. The run methods take a row of that filter
 * model, the index QML sees.
 *
 * The results model, its runner manager and every runner it loaded exist
 * only while searching needs them: made for the first query, and gone with
 * the search switched off or ReleaseAfterMs after the last query (owner
 * 2026-12-20: no memory for KDE's search while it is not used). Which
 * runners load is the user's KRunner plugin selection, as for Kickoff.
 */
class RunnerService : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)

public:
    explicit RunnerService(QObject *parent = nullptr);

    /** The apps the filter model leaves out of the runner results. */
    void setAppModel(AppFilterModel *apps);

    /** The KRunner results, while they exist (nullptr else). */
    [[nodiscard]] KRunner::ResultsModel *resultsModel() const;
    /** The results without the apps the grid already shows. */
    [[nodiscard]] RunnerFilterModel *filterModel();

    /** What the runners search for: @p text as the field holds it, and
     *  whether that is a command for the terminal (t:), which queries none.
     *  A fresh query's first character goes out at once, so results start
     *  landing; the keystrokes after it ride a short trailing debounce.
     *  Nothing is queried while the extra runners are off or the text is
     *  blank (review 2026-12-14, R1-DS (B): this was the QML pipeline's). */
    Q_INVOKABLE void setQuery(const QString &text, bool isCommand);
    /** The query the debounce holds, out now: a key that acts on the
     *  results (Enter) acts on what was typed, not on the query before it
     *  (review 2026-12-22, B6). */
    Q_INVOKABLE void flush();
    /** KDE's search on (General - Features): off, the results and every
     *  runner go at once; on, the query is applied - at once, with text in
     *  the field (review 2026-12-13, E2-DS). */
    void setEnabled(bool enabled);
    /** The runners allowed to load (empty: the user's selection), now and
     *  in the results made later. For the tests, which must run none. */
    void setAllowedRunners(const QStringList &ids);
    /** The debounce of the keystrokes after the first, in ms. */
    static constexpr int QueryDebounceMs = 50;
    /** How long after the last query the runners are let go, in ms. */
    static constexpr int ReleaseAfterMs = 60000;
    /** Let them go @p ms after the last query instead: for the tests. */
    void setReleaseAfter(int ms);
    /** Whether runners are still answering the query. */
    [[nodiscard]] bool busy() const;

    /** Run the result at @p row. Returns true if the UI should close. */
    Q_INVOKABLE bool run(int row);
    /** Run secondary action @p actionIndex of the result at @p row. */
    Q_INVOKABLE bool runAction(int row, int actionIndex);
    /** The favourite id of the result at @p row (#64): its "applications:"
     *  URL for an app or System Settings module, its file URL for a local
     *  file; empty when it has none (a calculator answer). */
    [[nodiscard]] Q_INVOKABLE QString favoriteId(int row) const;
    /** favoriteId()'s rule, from a match's data() and urls(). */
    [[nodiscard]] static QString favoriteIdFor(const QVariant &data, const QList<QUrl> &urls);

Q_SIGNALS:
    /** A result asked, when run, for this text in the search field (the
     *  calculator's answer, to go on with): KRunner's own request, from
     *  ResultsModel. run() returns false then. */
    void queryStringChangeRequested(const QString &text, int cursorPosition);
    void busyChanged();

private:
    void applyRunnerFavorites();
    [[nodiscard]] bool searching() const;
    void applyQuery();
    [[nodiscard]] QModelIndex sourceIndex(int row) const;
    // The results model, made when a query needs it.
    KRunner::ResultsModel *results();
    // The results and their runners gone.
    void release();

    QString m_queryText;
    bool m_queryIsCommand = false;
    bool m_enabled = false;
    QStringList m_allowedRunners;
    QTimer m_queryDebounce;
    QTimer m_release;
    KRunner::ResultsModel *m_results = nullptr;
    RunnerFilterModel m_filterModel;
    KSharedConfig::Ptr m_krunnerConfig;
    KConfigWatcher::Ptr m_krunnerWatcher;
};
