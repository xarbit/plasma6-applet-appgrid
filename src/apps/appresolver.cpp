/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "apps/appresolver.h"
#include "apps/appfields.h"
#include "common/iconname.h"

#include "apps/defaultappsresolver.h"
#include "apps/documentinfo.h"

#include "apps/appactionid.h"
#include "apps/appurl.h"
#include "apps/favoriteid.h"
#include "apps/installsource.h"

#include <QDir>
#include <QFileInfo>
#include <QMimeDatabase>

namespace AppResolver
{
namespace
{
Target resolveDocument(const QString &id)
{
    const QUrl url = FavoriteId::documentUrl(id);
    Target target;
    target.documentUrl = url;
    target.name = url.fileName().isEmpty() ? url.toString() : url.fileName();
    // Nothing here touches the file: this runs on the GUI thread, in data()
    // and the favourites' filter. What a local file is - gone (a dead
    // favourite), or its type - comes from DocumentInfo, learnt through KIO;
    // a remote URL is assumed reachable.
    if (url.isLocalFile()) {
        if (const auto info = DocumentInfo::instance()->known(url)) {
            if (!info->exists) {
                return {};
            }
            if (const auto &desktop = info->desktop) {
                // Its own name and icon only when KDE trusts it: an untrusted
                // file could call itself anything - "Firefox", with its icon.
                if (desktop->trusted && !desktop->name.isEmpty()) {
                    target.name = desktop->name;
                }
                // A name or a local path, as an app's (review 2026-12-22, A3).
                const QString icon = desktop->trusted ? IconName::safe(desktop->icon) : QString();
                target.icon = icon.isEmpty() ? QStringLiteral("application-x-desktop") : icon;
                target.desktopApplication = desktop->kind == DocumentInfo::Desktop::Application;
                // A link's URL only when trusted: an untrusted one could hand
                // any scheme to its handler, unseen (review 2026-12-18). Else
                // the file opens, as text.
                if (desktop->kind == DocumentInfo::Desktop::Link && desktop->trusted) {
                    target.desktopLink = desktop->link;
                }
                return target;
            }
            if (!info->icon.isEmpty()) {
                target.icon = info->icon;
                return target;
            }
        }
    }
    // A web link (#243): host and path, without "https://" or "www.";
    // its favicon once learnt (DocumentInfo), else a browser icon.
    if (DocumentInfo::isWebLink(url)) {
        QString host = url.host();
        if (host.startsWith(QLatin1String("www."))) {
            host = host.mid(4);
        }
        QString path = url.path();
        while (path.endsWith(QLatin1Char('/'))) {
            path.chop(1);
        }
        target.name = host + path;
        const auto info = DocumentInfo::instance()->known(url);
        target.icon = info && !info->icon.isEmpty() ? info->icon : QStringLiteral("internet-web-browser");
        return target;
    }
    // Until KIO answers, or for a remote URL: the type by the name alone.
    const QList<QMimeType> byName = QMimeDatabase().mimeTypesForFileName(url.fileName());
    target.icon = byName.isEmpty() ? QStringLiteral("unknown") : byName.first().iconName();
    return target;
}
}

KService::Ptr serviceOf(const QString &id)
{
    if (id.isEmpty() || FavoriteId::isDocument(id)) {
        return {};
    }
    if (id.startsWith(AppUrl::PreferredScheme)) {
        const QString storageId = DefaultAppsResolver::roleDefault(id.mid(AppUrl::PreferredScheme.size()));
        return storageId.isEmpty() ? KService::Ptr() : serviceOf(storageId);
    }
    const QString storageId = AppActionId::parse(id).storageId;
    // An app by the path of its .desktop file: only as the menu knows it
    // (KSycoca, in memory). serviceByStorageId() would parse the file here,
    // on the GUI thread, in every row's data() and every key - a dead mount
    // hung the launcher (review 2026-12-18). One outside the menu is the
    // file, which DocumentInfo reads off this thread (resolveDocument).
    if (QDir::isAbsolutePath(storageId)) {
        return KService::serviceByDesktopPath(storageId);
    }
    // Tries the menu id, then the desktop path, the file and the desktop name.
    return KService::serviceByStorageId(storageId);
}

Target resolve(const QString &id)
{
    if (id.isEmpty()) {
        return {};
    }
    if (FavoriteId::isDocument(id)) {
        return resolveDocument(id);
    }
    const AppActionId::Parsed parsed = AppActionId::parse(id);
    Target target;
    target.service = serviceOf(id);
    // An app by the path of a .desktop file outside the menu (Kickoff's
    // spelling, #243): the file - DocumentInfo reads it off the GUI thread,
    // and it shows its own name and icon only when KDE trusts it; it runs
    // as an application through KIO, which checks the same file, or as a
    // link opens its URL.
    if (QDir::isAbsolutePath(parsed.storageId) && (!target.service || !target.service->isApplication())) {
        return resolveDocument(parsed.storageId);
    }
    if (!target.service) {
        return {};
    }
    if (!parsed.actionName.isEmpty()) {
        target.action = AppActionId::resolveAction(target.service, parsed.actionName);
    }
    if (target.action) {
        target.name = target.action->text();
        target.icon = IconName::safe(target.action->icon().isEmpty() ? target.service->icon() : target.action->icon());
    } else {
        target.name = target.service->name();
        target.icon = IconName::safe(target.service->icon());
    }
    return target;
}

QList<KServiceAction> actions(const KService::Ptr &service)
{
    QList<KServiceAction> labelled;
    if (!service) {
        return labelled;
    }
    const auto all = service->actions();
    for (const KServiceAction &action : all) {
        if (!action.text().isEmpty()) {
            labelled.append(action);
        }
    }
    return labelled;
}

QVariantMap actionData(const QString &id)
{
    const Target target = resolve(id);
    if (!target.action) {
        return {};
    }
    // The action's fields, its app's install source (review 2026-12-14
    // second round, A2-DS), under the one vocabulary (AppFields, R1-A); the
    // storage id is the action's own, which callers look it up by.
    AppFields::Fields fields;
    fields.name = target.name;
    fields.icon = target.icon;
    fields.genericName = target.service->genericName();
    fields.comment = target.service->comment();
    fields.desktopFile = target.service->entryPath();
    fields.installSource = InstallSource::of(target.service);
    return AppFields::toMap(fields, id);
}
}
