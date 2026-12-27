/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QSharedData> // QExplicitlySharedDataPointer (KSharedConfig::Ptr)
#include <QString>
#include <QStringList>
#include <QVariant>

class KSharedConfig;

/**
 * Reading KRunner's results and settings: the app a services-runner result
 * stands for, and the user's favourite runners.
 */
namespace RunnerResults
{
/** First .desktop local-file path from a KRunner row's "urls" role value
 *  (@p urlsData holds a QList<QUrl>), or empty. Maps a services-runner result
 *  back to its desktop file; the caller takes fileName() for the storage id. */
[[nodiscard]] QString desktopPathFromRunnerUrls(const QVariant &urlsData);

/** Storage id for a KRunner row's "urls" role value, or empty: the desktop
 *  file ID of desktopPathFromRunnerUrls() - one spelling of the "runner
 *  result → app storage id" rule shared by the runner-backed models. */
[[nodiscard]] QString runnerStorageId(const QVariant &urlsData);

/** The desktop file ID of a .desktop @p path (Desktop Entry spec): its path
 *  below one of the session's applications directories (XDG_DATA_HOME,
 *  XDG_DATA_DIRS), "/" turned to "-" - applications/kde/foo.desktop is
 *  kde-foo.desktop. None for a file outside them: no installed app, a file
 *  (review 2026-12-22, B-App1; 2026-12-27, B2-DS). (The basename
 *  alone missed apps in subdirectories: review 2026-12-13, B3-DS.) */
[[nodiscard]] QString desktopFileId(const QString &path);

/** Ordered favorite runner plugin IDs from a krunnerrc-shaped @p config: the
 *  [Plugins][Favorites] "plugins" entry. These are the runners KRunner pins
 *  first, in this order; AppGrid feeds them to ResultsModel::setFavoriteIds so
 *  its search results follow the same plugin arrangement the user configured
 *  (#180). Empty when unset or @p config is null. The config is passed in
 *  (rather than opened here) so this stays unit-testable against a temp file. */
[[nodiscard]] QStringList readRunnerFavorites(const QExplicitlySharedDataPointer<KSharedConfig> &config);
}
