/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QAbstractListModel>

#include "apps/appfiltermodel.h"
#include "search/runnerfiltermodel.h"

/**
 * @brief Unified search model combining app results and KRunner results.
 *
 * Concatenates AppFilterModel rows (apps) with RunnerFilterModel rows
 * (KRunner) into a single list with unified role names. Enables one
 * ListView for all search results.
 */
class UnifiedSearchModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int appResultCount READ appResultCount NOTIFY resultCountsChanged)
    Q_PROPERTY(int runnerResultCount READ runnerResultCount NOTIFY resultCountsChanged)
    Q_PROPERTY(int favoriteResultCount READ favoriteResultCount NOTIFY resultCountsChanged)

public:
    enum Roles {
        ResultTypeRole = Qt::UserRole + 100,
        NameRole,
        IconRole,
        SubtextRole,
        // Section grouping: empty for app rows (one "Applications" section), the
        // runner's own category for runner rows (Files, Calculator, …).
        // A runner result's own category, as KRunner gives it; empty for an app.
        CategoryRole,
        // The section the row is listed under, labelled for display.
        SectionRole,
        StorageIdRole,
        DesktopFileRole,
        IsNewRole,
        IsHiddenRole,
        ShortcutNumberRole,
        SourceIndexRole,
        InstallSourceRole,
        RunnerActionsCountRole,
        IsRunnerActionRole,
        MultiLineRole,
    };
    Q_ENUM(Roles)

    explicit UnifiedSearchModel(QObject *parent = nullptr);

    void setAppModel(AppFilterModel *model);
    void setRunnerModel(RunnerFilterModel *model);

    /** Describe an app result by its GenericName ("Web Browser") rather than
     *  its Comment, as Kickoff does; opt-in (#210). Either falls back to the
     *  other where it is empty or only repeats the name. */
    void setDescribeByGenericName(bool enabled);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    [[nodiscard]] int appResultCount() const;
    [[nodiscard]] int runnerResultCount() const;
    /** The favourites found that are no app - files, web links, .desktop
     *  files outside the menu (#243): their own section, after the apps,
     *  before the runners. Ranked with the apps (AppFilterModel). */
    [[nodiscard]] int favoriteResultCount() const;

    [[nodiscard]] Q_INVOKABLE QVariantMap get(int row) const;
    /** The section label of an app row (@p isApp) or of a runner row of
     *  @p runnerCategory: "Applications", "Plasma Plugins (<category>)" or
     *  "Plasma Plugins". The category is text: a "<" cannot open a tag in
     *  the section header (which reads markup). */
    [[nodiscard]] static QString sectionLabel(bool isApp, const QString &runnerCategory);
    /** The favourites' section label. */
    [[nodiscard]] static QString favoritesSectionLabel();

    /** Take in a source change now, not on the next event-loop pass: rows and
     *  counts are the sources' as they are. The search calls it before Enter
     *  reads the top result - after the last keystroke the reset was still
     *  queued, and the old count read over the new rows (review 2026-12-13,
     *  B1-DS). */
    Q_INVOKABLE void sync();

    // Single icon-name read for a row — avoids building the full get() map just
    // to show the selected result's icon in the search field (per keystroke).
    [[nodiscard]] Q_INVOKABLE QString iconNameAt(int row) const;

    // Secondary actions for a KRunner row (e.g. calculator "Copy result").
    // Empty list for app rows or when the runner provides no actions.
    // Each entry is {id, icon, text, index}: index is KRunner's, the one
    // runAction() takes (empty actions are left out of this list).
    [[nodiscard]] Q_INVOKABLE QVariantList runnerActions(int row) const;

Q_SIGNALS:
    // Emitted after a reset so the appResultCount/runnerResultCount bindings
    // re-evaluate; the model resets (modelReset) rather than emitting
    // layoutChanged, so the count properties need their own notify.
    void resultCountsChanged();
    /**
     * Around each rebuild from the sources (a re-rank, late runner results):
     * aboutToRebuild() before the reset, rebuilt() after it. A row index then
     * may name another result - starring one re-ranks it - so the list keeps
     * its selection on the result, not the index (QA 2026-12-14, QA2).
     */
    void aboutToRebuild();
    void rebuilt();

private Q_SLOTS:
    void onSourceChanged();
    void doReset();
    // The runner model's roles, by name: again whenever its source changes.
    void readRunnerRoles();

private:
    // Raw KRunner ActionsRole list (QVariant-wrapped KRunner::Action) for a
    // proxy row, with the app-row / bounds guards applied. Shared by
    // runnerActions() and runnerActionsCount().
    [[nodiscard]] QVariantList rawRunnerActions(int row) const;
    // Number of non-empty actions without building the {id,icon,text} maps —
    // for the RunnerActionsCountRole read that only needs the count.
    [[nodiscard]] int runnerActionsCount(int row) const;

    // Forward a source model's structural-change signals to onSourceChanged().
    // Shared by setAppModel() + setRunnerModel().
    void connectSourceSignals(QAbstractItemModel *model);

    AppFilterModel *m_appModel = nullptr;
    RunnerFilterModel *m_runnerModel = nullptr;
    int m_runnerSubtextRole = -1;
    int m_runnerCategoryRole = -1;
    int m_runnerUrlsRole = -1;
    int m_runnerActionsRole = -1;
    int m_runnerMultiLineRole = -1;
    bool m_resetPending = false;
    bool m_describeByGenericName = false;
    // Row counts of both sources as of the last reset (m_appCount: the app
    // model's - apps and favourites). rowCount() and the row split use
    // these, not the live source counts, so the row count only changes
    // together with a reset the view is told about.
    int m_appCount = 0;
    int m_runnerCount = 0;
    // The app model's rows split as of the last reset: the apps', then the
    // favourites' that are no app - each a row of m_appModel.
    QList<int> m_appRows;
    QList<int> m_favoriteRows;
    // Row @p row of this model that is an app or a favourite: its row in
    // m_appModel, or -1 for a runner row.
    [[nodiscard]] int appModelRow(int row) const;
    // Split the app model's rows into m_appRows and m_favoriteRows, and
    // count them: inside a reset only.
    void splitAppRows();
};
