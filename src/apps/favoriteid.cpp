/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "apps/favoriteid.h"

#include "apps/appactionid.h"
#include "apps/appurl.h"

#include <KProtocolInfo>

#include <QDir>
#include <QStandardPaths>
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
    // The scheme and nothing after it names no app: no favourite, not one
    // keyed "applications:".
    if (AppUrl::stripScheme(id).isEmpty()) {
        return {};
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
    // An app the menu does not know (uninstalled, or no resolver), or a
    // preferred:// role: an app gets the scheme all the same, so its bare
    // and prefixed spellings are one stored form; a role stays as it is.
    // Left as it came, "x.desktop" and "applications:x.desktop" were two
    // favourites, and removing one left the other (#243).
    return AppUrl::toFavoriteId(id);
}

QUrl FavoriteId::documentUrl(const QString &id)
{
    if (id.startsWith(QLatin1Char('/'))) {
        return QUrl::fromLocalFile(id);
    }
    QUrl url(id);
    // "file://localhost/x" is the local file /x (RFC 8089). Qt reads the
    // host as a network share: the path became "//localhost/x", and the
    // key "/localhost/x" - another file (#243).
    if (url.scheme() == QLatin1String("file") && url.host().compare(QLatin1String("localhost"), Qt::CaseInsensitive) == 0) {
        url.setHost(QString());
    }
    return url;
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

QString FavoriteId::ofDroppedUrl(const QUrl &url)
{
    if (!url.isLocalFile()) {
        // A URL KIO can open - a web link, a share, an ftp or sftp file -
        // as Kicker and Kickoff take one: its URL (#243). One of a scheme
        // KIO does not know (javascript:) they cannot show either.
        return url.isValid() && KProtocolInfo::isKnownProtocol(url) ? url.toString() : QString();
    }
    const QString path = QDir::cleanPath(url.toLocalFile());
    if (path.endsWith(QLatin1String(".desktop"))) {
        // In an applications directory, by its path as given - no
        // canonicalPath(), which would touch the file. A symlink there to a
        // file elsewhere is an app as KDE has it; one elsewhere to a file
        // there stays a document.
        for (const QString &dir : QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation)) {
            const QString prefix = QDir::cleanPath(dir) + QLatin1Char('/');
            if (path.startsWith(prefix)) {
                QString menuId = path.mid(prefix.size());
                menuId.replace(QLatin1Char('/'), QLatin1Char('-'));
                return AppUrl::toFavoriteId(menuId);
            }
        }
        // Elsewhere: an app by its path, as Kickoff links one
        // ("applications:/…/x.desktop", the applications agent) - one
        // favourite whichever launcher added it.
        return AppUrl::Scheme + path;
    }
    return url.toString();
}

bool FavoriteId::isNoApp(const QString &id)
{
    return isDocument(id) || QDir::isAbsolutePath(AppActionId::parse(id).storageId);
}

QString FavoriteId::noAppTarget(const QString &id)
{
    // Only an app's jump action is cut off: a "?" in a file name or a web
    // address is part of it (review 2026-12-27, A3-DS, C6-DS).
    const AppActionId::Parsed parsed = AppActionId::parse(id);
    const bool appAction = !parsed.actionName.isEmpty() && parsed.storageId.endsWith(QLatin1String(".desktop"));
    return appAction ? parsed.storageId : id;
}
