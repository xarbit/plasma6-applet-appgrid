/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "search/runnerresults.h"

#include <KConfigGroup>
#include <KSharedConfig>

#include <QFileInfo>
#include <QList>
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
    static const QLatin1String marker("/applications/");
    const qsizetype at = path.lastIndexOf(marker);
    if (at < 0) {
        return QFileInfo(path).fileName();
    }
    return path.mid(at + marker.size()).replace(QLatin1Char('/'), QLatin1Char('-'));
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
