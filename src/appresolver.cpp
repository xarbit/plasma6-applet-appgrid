/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "appresolver.h"
#include "iconname.h"

#include "defaultappsresolver.h"
#include "documentinfo.h"

#include "appactionid.h"
#include "favoriteid.h"
#include "installsource.h"

#include <QMimeDatabase>

namespace AppResolver
{
namespace
{
Target resolveDocument(const QString &id)
{
    // A bare local path is a file; anything else is taken as a URL.
    const QUrl url = id.startsWith(QLatin1Char('/')) ? QUrl::fromLocalFile(id) : QUrl(id);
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
            if (!info->icon.isEmpty()) {
                target.icon = info->icon;
                return target;
            }
        }
    }
    // Until KIO answers, or for a remote URL: the type by the name alone.
    const QList<QMimeType> byName = QMimeDatabase().mimeTypesForFileName(url.fileName());
    target.icon = byName.isEmpty() ? QStringLiteral("unknown") : byName.first().iconName();
    return target;
}
}

Target resolve(const QString &id)
{
    if (id.isEmpty()) {
        return {};
    }
    if (FavoriteId::isDocument(id)) {
        return resolveDocument(id);
    }
    // preferred://<role> - Kickoff's spelling of "the user's browser" (and
    // mail, file manager, terminal) - stands for that role's default app,
    // whichever it is now (review 2026-12-13, A2-DS).
    static const QLatin1String kPreferred("preferred://");
    if (id.startsWith(kPreferred)) {
        const QString storageId = DefaultAppsResolver::roleDefault(id.mid(kPreferred.size()));
        return storageId.isEmpty() ? Target{} : resolve(storageId);
    }

    const AppActionId::Parsed parsed = AppActionId::parse(id);
    Target target;
    // Tries the menu id, then the desktop path, the file and the desktop name.
    target.service = KService::serviceByStorageId(parsed.storageId);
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
    return {
        {QStringLiteral("name"), target.name},
        {QStringLiteral("iconName"), target.icon},
        {QStringLiteral("desktopFile"), target.service->entryPath()},
        {QStringLiteral("storageId"), id},
        {QStringLiteral("genericName"), target.service->genericName()},
        {QStringLiteral("comment"), target.service->comment()},
        // The app's, as AppFieldsCache gives a favourite (review 2026-12-14
        // second round, A2-DS: it was left empty).
        {QStringLiteral("installSource"), InstallSource::of(target.service)},
    };
}
}
