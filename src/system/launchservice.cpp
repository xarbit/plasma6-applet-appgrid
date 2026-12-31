/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "system/launchservice.h"
#include "common/iconname.h"

#include "apps/appactionid.h"
#include "apps/appresolver.h"
#include "apps/appurl.h"
#include "apps/documentinfo.h"
#include "common/appgridconstants.h"
#include "system/applauncher.h"

#include <KApplicationTrader>
#include <KIO/ApplicationLauncherJob>
#include <KPropertiesDialog>
#include <KService>
#include <PlasmaActivities/ResourceInstance>

#include <QMimeDatabase>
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
        break;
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
    if (!key.isEmpty()) {
        KActivities::ResourceInstance::notifyAccessed(QUrl(AppUrl::Scheme + key), QString(AppGrid::ApplicationId));
    }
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
        // A .desktop file the menu does not list, run as an application:
        // the storage id KService gives it - its path - as every launcher
        // records it.
        if (howToStart(target) == How::RunDesktopFile) {
            return KService(target.documentUrl.toLocalFile()).storageId();
        }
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
    // No key, no report (setReportsUse).
    m_starter(target, m_reportsUse ? launchKey(target) : QString());
    if (target.service) {
        Q_EMIT appLaunched(target.service->storageId());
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

void LaunchService::setReportsUse(bool reports)
{
    m_reportsUse = reports;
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

namespace
{
// The file a favourite @p id is, or an empty URL: not an app, a web link
// or a .desktop file.
QUrl fileOf(const QString &id)
{
    const AppResolver::Target target = AppResolver::resolve(id);
    if (target.service || !target.documentUrl.isValid() || DocumentInfo::isWebLink(target.documentUrl)
        || target.documentUrl.path().endsWith(QLatin1String(".desktop"))) {
        return {};
    }
    return target.documentUrl;
}

// A .desktop file the menu does not list - an app, or a link KIO follows -
// on this machine: the file, whose properties are what there is to edit.
QUrl appFileOf(const QString &id)
{
    const AppResolver::Target target = AppResolver::resolve(id);
    if (target.service || !target.documentUrl.isLocalFile() || !target.documentUrl.path().endsWith(QLatin1String(".desktop"))) {
        return {};
    }
    return target.documentUrl;
}
}

bool LaunchService::isFile(const QString &id) const
{
    return !fileOf(id).isEmpty();
}

bool LaunchService::isAppFile(const QString &id) const
{
    return !appFileOf(id).isEmpty();
}

QVariantList LaunchService::openWithFor(const QString &id) const
{
    const QUrl url = fileOf(id);
    if (url.isEmpty()) {
        return {};
    }
    QString mimeType;
    if (const auto info = DocumentInfo::instance()->known(url)) {
        mimeType = info->mimeType;
    }
    if (mimeType.isEmpty()) {
        mimeType = QMimeDatabase().mimeTypeForFile(url.fileName(), QMimeDatabase::MatchExtension).name();
    }
    QVariantList out;
    for (const KService::Ptr &service : KApplicationTrader::queryByMimeType(mimeType)) {
        out.append(QVariantMap{{QStringLiteral("name"), service->name()},
                               {QStringLiteral("icon"), IconName::safe(service->icon())},
                               {QStringLiteral("entryPath"), service->entryPath()}});
    }
    return out;
}

void LaunchService::openWith(const QString &entryPath, const QString &id)
{
    const QUrl url = fileOf(id);
    // An installed application only: one the menu knows by this path.
    const KService::Ptr service = KService::serviceByDesktopPath(entryPath);
    if (url.isEmpty() || !service) {
        return;
    }
    auto *job = new KIO::ApplicationLauncherJob(service);
    job->setUrls({url});
    AppLauncher::start(job);
}

void LaunchService::showProperties(const QString &id)
{
    // A file's, or the .desktop file of an app outside the menu - where its
    // name, icon and command are edited, as Dolphin does.
    const QUrl url = isFile(id) ? fileOf(id) : appFileOf(id);
    // Not modal: a modal one runs its own event loop - in plasmashell, for
    // the Panel widget, the whole shell would wait on it.
    if (!url.isEmpty()) {
        KPropertiesDialog::showDialog(url, nullptr, false);
    }
}
