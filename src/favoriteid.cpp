/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "favoriteid.h"

#include "appactionid.h"
#include "appurl.h"

#include <QDir>
#include <QUrl>

QString FavoriteId::normalized(const QString &id, const MenuIdResolver &menuIdResolver)
{
    if (id.isEmpty()) {
        return {};
    }
    if (isDocument(id)) {
        // Two paths to one file through a symlink are two favourites: telling
        // them apart would need the file system.
        const QUrl url = documentUrl(id);
        return url.isLocalFile() ? QDir::cleanPath(url.toLocalFile()) : url.toString();
    }
    // A jump-list action keeps its action, as stored (#64) - only the scheme
    // is added, so the bare and the prefixed spelling are one favourite
    // (review 2026-12-14 second round, C4-DS).
    if (AppActionId::hasAction(id)) {
        return id.startsWith(AppUrl::Scheme) ? id : AppUrl::Scheme + id;
    }
    const QString menuId = menuIdResolver(AppActionId::parse(id).storageId);
    if (!menuId.isEmpty()) {
        return AppUrl::Scheme + menuId;
    }
    return id;
}

QUrl FavoriteId::documentUrl(const QString &id)
{
    return id.startsWith(QLatin1Char('/')) ? QUrl::fromLocalFile(id) : QUrl(id);
}

bool FavoriteId::isDocument(const QString &id)
{
    if (id.isEmpty()) {
        return false;
    }
    if (id.startsWith(QLatin1Char('/'))) {
        return true;
    }
    const QString scheme = QUrl(id).scheme();
    if (scheme.isEmpty() || scheme == QLatin1String("applications") || scheme == QLatin1String("preferred")) {
        return false;
    }
    // A storage id may hold a colon ("My:App.desktop"), which QUrl reads as a
    // scheme: a bare .desktop id (an action's too) without "//" is an app
    // (review 2026-12-13, C3-GLM). A document URL to a .desktop file says
    // file:// (or is a path).
    return id.contains(QLatin1String("//")) || !AppActionId::parse(id).storageId.endsWith(QLatin1String(".desktop"));
}

QStringList FavoriteId::variantsOf(const QStringList &stored, const QString &id, const MenuIdResolver &menuIdResolver)
{
    const auto normalize = [&menuIdResolver](const QString &entry) {
        return normalized(entry, menuIdResolver);
    };
    const QString target = normalize(id);
    if (target.isEmpty()) {
        return {};
    }
    QStringList variants;
    for (const QString &entry : stored) {
        if (!variants.contains(entry) && normalize(entry) == target) {
            variants.append(entry);
        }
    }
    return variants;
}

QStringList FavoriteId::plainIds(const QStringList &stored)
{
    QStringList ids;
    ids.reserve(stored.size());
    for (const QString &entry : stored) {
        if (!entry.isEmpty()) {
            ids.append(AppUrl::stripScheme(entry));
        }
    }
    return ids;
}
