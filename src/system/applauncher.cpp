/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "system/applauncher.h"

#include "appgrid_debug.h"

#include <KIO/ApplicationLauncherJob>
#include <KIO/JobUiDelegateFactory>
#include <KIO/OpenUrlJob>

#include <QDebug>
#include <QUrl>

namespace AppLauncher
{
void start(KJob *job)
{
    // No parent window: the launcher closes as the app starts, so a dialog
    // the job shows (open with, an untrusted program) would sit on a hidden
    // window - on Wayland misplaced or not shown. Review 2026-12-14 second
    // round, C8-DS: no change.
    job->setUiDelegate(KIO::createDefaultJobUiDelegate(KJobUiDelegate::AutoHandlingEnabled, nullptr));
    QObject::connect(job, &KJob::finished, job, [](KJob *finished) {
        if (finished->error()) {
            qCWarning(APPGRID) << "launch failed:" << finished->errorString();
        }
    });
    job->start();
}

bool launch(const KService::Ptr &service)
{
    if (!service) {
        return false;
    }
    start(new KIO::ApplicationLauncherJob(service));
    return true;
}

void launch(const KServiceAction &action)
{
    start(new KIO::ApplicationLauncherJob(action));
}

void open(const QUrl &url)
{
    // As Kicker's FileEntry::run: KIO asks before it runs an executable.
    auto *job = new KIO::OpenUrlJob(url);
    job->setShowOpenOrExecuteDialog(true);
    start(job);
}

void openAsText(const QUrl &url)
{
    // A type given: KIO does not read the file as a .desktop entry.
    start(new KIO::OpenUrlJob(url, QStringLiteral("text/plain")));
}

void runDesktopFile(const QString &path)
{
    start(new KIO::ApplicationLauncherJob(KService::Ptr(new KService(path))));
}
}
