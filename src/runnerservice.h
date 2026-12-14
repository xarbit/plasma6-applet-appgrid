/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "runnerfiltermodel.h"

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
 */
class RunnerService : public QObject
{
    Q_OBJECT

public:
    explicit RunnerService(QObject *parent = nullptr);

    /** The apps the filter model leaves out of the runner results. */
    void setAppModel(AppFilterModel *apps);

    /** The KRunner results; QML sets its queryString. */
    [[nodiscard]] KRunner::ResultsModel *resultsModel() const;
    /** The results without the apps the grid already shows. */
    [[nodiscard]] RunnerFilterModel *filterModel();

    /** What the runners search for: @p text as the field holds it, and
     *  whether that is a prefix command (t:, /, …) - those query no runner.
     *  A fresh query's first character goes out at once, so results start
     *  landing; the keystrokes after it ride a short trailing debounce.
     *  Nothing is queried while the extra runners are off or the text is
     *  blank (review 2026-12-14, R1-DS (B): this was the QML pipeline's). */
    Q_INVOKABLE void setQuery(const QString &text, bool inPrefix);
    /** "Use extra runners": off clears the query, on applies it - at once,
     *  with text in the field (review 2026-12-13, E2-DS). */
    void setExtraRunners(bool enabled);
    /** The debounce of the keystrokes after the first, in ms. */
    static constexpr int QueryDebounceMs = 50;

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

private:
    void applyRunnerFavorites();
    [[nodiscard]] bool searching() const;
    void applyQuery();
    [[nodiscard]] QModelIndex sourceIndex(int row) const;

    QString m_queryText;
    bool m_queryInPrefix = false;
    bool m_extraRunners = false;
    QTimer m_queryDebounce;
    KRunner::ResultsModel *m_results = nullptr;
    RunnerFilterModel m_filterModel;
    KSharedConfig::Ptr m_krunnerConfig;
    KConfigWatcher::Ptr m_krunnerWatcher;
};
