/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "launchservice.h"
#include "iconname.h"

#include "appactionid.h"
#include "appgridconstants.h"
#include "applauncher.h"
#include "appresolver.h"
#include "appurl.h"

#include <PlasmaActivities/ResourceInstance>
#include <QUrl>
#include <QVariantMap>

#include <utility>

namespace
{
void startAndReport(const AppResolver::Target &target, const QString &key)
{
    switch (LaunchService::howToStart(target)) {
    case LaunchService::How::RunDesktopFile:
        AppLauncher::runDesktopFile(target.documentUrl.toLocalFile());
        return;
    case LaunchService::How::OpenLink:
        AppLauncher::open(target.desktopLink);
        return;
    case LaunchService::How::OpenDocument:
        AppLauncher::open(target.documentUrl);
        return;
    case LaunchService::How::OpenAsText:
        AppLauncher::openAsText(target.documentUrl);
        return;
    case LaunchService::How::Action:
        if (target.action) { // howToStart's case; said again for the compiler
            AppLauncher::launch(*target.action);
        }
        break;
    case LaunchService::How::Service:
        AppLauncher::launch(target.service);
        break;
    }
    // The convention Kicker, Kickoff and friends use: the resource is
    // "applications:<id>", tagged with our agent so tools can attribute the
    // launch to AppGrid.
    KActivities::ResourceInstance::notifyAccessed(QUrl(AppUrl::Scheme + key), QString(AppGrid::ApplicationId));
}
}

LaunchService::How LaunchService::howToStart(const AppResolver::Target &target)
{
    if (target.service) {
        return target.action ? How::Action : How::Service;
    }
    if (target.desktopApplication && target.documentUrl.isLocalFile()) {
        return How::RunDesktopFile;
    }
    if (target.desktopLink.isValid()) {
        return How::OpenLink;
    }
    if (target.documentUrl.path().endsWith(QLatin1String(".desktop"))) {
        return How::OpenAsText;
    }
    return How::OpenDocument;
}

LaunchService::LaunchService(QObject *parent)
    : LaunchService(startAndReport, parent)
{
}

LaunchService::LaunchService(Starter starter, QObject *parent)
    : QObject(parent)
    , m_starter(std::move(starter))
{
}

QString LaunchService::launchKey(const AppResolver::Target &target)
{
    if (!target.service) {
        return {};
    }
    return AppActionId::compose(target.service->storageId(), target.action ? target.action->name() : QString());
}

bool LaunchService::launch(const QString &id)
{
    const AppResolver::Target target = AppResolver::resolve(id);
    if (!target.isValid()) {
        return false;
    }
    const QString key = launchKey(target);
    m_starter(target, key);
    // A document is no app: nothing counted.
    if (target.service) {
        Q_EMIT appLaunched(key);
    }
    return true;
}

bool LaunchService::launchAction(const QString &storageId, const QString &actionName)
{
    if (storageId.isEmpty() || actionName.isEmpty()) {
        return false;
    }
    return launch(AppActionId::compose(AppActionId::parse(storageId).storageId, actionName));
}

QVariantList LaunchService::appActions(const QString &storageId) const
{
    QVariantList result;
    const auto actions = AppResolver::actions(AppResolver::serviceOf(storageId));
    for (const KServiceAction &action : actions) {
        result.append(QVariantMap{
            {QStringLiteral("text"), action.text()},
            {QStringLiteral("icon"), IconName::safe(action.icon())},
            {QStringLiteral("name"), action.name()},
        });
    }
    return result;
}
