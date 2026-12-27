/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "search/runnerresults.h"

#include <KConfigGroup>
#include <KSharedConfig>

#include <QList>
#include <QStandardPaths>
#include <QUrl>

namespace RunnerResults
{
QString desktopPathFromRunnerUrls(const QVariant &urlsData)
{
    const auto urls = urlsData.value<QList<QUrl>>();
    for (const auto &url : urls) {
        const auto path = url.toLocalFile();
        if (path.endsWith(QLatin1String(".desktop"))) {
            return path;
        }
    }
    return {};
}

QString desktopFileId(const QString &path)
{
    // Below one of the session's applications directories, the deepest that
    // holds it: a folder merely named "applications" elsewhere holds files,
    // not apps (review 2026-12-27, B2-DS).
    QString below;
    const QStringList dirs = QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation);
    for (const QString &dir : dirs) {
        const QString prefix = dir.endsWith(QLatin1Char('/')) ? dir : dir + QLatin1Char('/');
        if (path.startsWith(prefix) && (below.isEmpty() || path.size() - prefix.size() < below.size())) {
            below = path.mid(prefix.size());
        }
    }
    return below.replace(QLatin1Char('/'), QLatin1Char('-'));
}

QString runnerStorageId(const QVariant &urlsData)
{
    const QString path = desktopPathFromRunnerUrls(urlsData);
    return path.isEmpty() ? QString() : desktopFileId(path);
}

QStringList readRunnerFavorites(const QExplicitlySharedDataPointer<KSharedConfig> &config)
{
    if (!config) {
        return {};
    }
    // krunnerrc shape: [Plugins][Favorites] plugins=id1,id2,…
    return config->group(QStringLiteral("Plugins")).group(QStringLiteral("Favorites")).readEntry("plugins", QStringList());
}
}
