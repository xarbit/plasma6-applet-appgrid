/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "apps/documentinfo.h"

#include <KFileItem>
#include <KIO/StatJob>

#include <KDesktopFile>
#include <KDirNotify>

#include <QCoreApplication>
#include <QDBusConnection>
#include <QPointer>
#include <QThreadPool>

#include <utility>

namespace
{
// An answer older than this is still shown, but looked up again: a file
// deleted since leaves the favourites, as when it was checked on every read.
constexpr qint64 kFreshMs = 30000;
// A web link's favicon: KIO's cache keeps it fresh; asked again daily, so an
// offline launcher does not knock on the site every half minute.
constexpr qint64 kWebFreshMs = qint64(24) * 3600 * 1000;
}

DocumentInfo *DocumentInfo::instance()
{
    static DocumentInfo *info = new DocumentInfo(QCoreApplication::instance());
    return info;
}

DocumentInfo::DocumentInfo(QObject *parent)
    : QObject(parent)
{
    // KIO's change notifications, from any sender (#243).
    auto *notify = new OrgKdeKDirNotifyInterface(QString(), QString(), QDBusConnection::sessionBus(), this);
    connect(notify, &OrgKdeKDirNotifyInterface::FilesRemoved, this, qOverload<const QStringList &>(&DocumentInfo::touched));
    connect(notify, &OrgKdeKDirNotifyInterface::FilesChanged, this, qOverload<const QStringList &>(&DocumentInfo::touched));
    connect(notify, &OrgKdeKDirNotifyInterface::FilesAdded, this, [this](const QString &directory) {
        touched(QStringList{directory});
    });
    const auto both = [this](const QString &src, const QString &dst) {
        touched(QStringList{src, dst});
    };
    connect(notify, &OrgKdeKDirNotifyInterface::FileRenamed, this, both);
    connect(notify, &OrgKdeKDirNotifyInterface::FileMoved, this, both);
    connect(notify, &OrgKdeKDirNotifyInterface::FileRenamedWithLocalPath, this, [both](const QString &src, const QString &dst, const QString &) {
        both(src, dst);
    });
}

void DocumentInfo::touched(const QStringList &urls)
{
    QList<QUrl> parsed;
    for (const QString &url : urls) {
        parsed.append(QUrl(url));
    }
    touched(parsed);
}

void DocumentInfo::touched(const QList<QUrl> &urls)
{
    // ponytail: known x notified, both small (kMaxKnown; a notification
    // names a few files or one directory).
    const QList<QUrl> files = m_known.keys();
    for (const QUrl &file : files) {
        for (const QUrl &url : urls) {
            // isParentOf takes a directory with or without its slash.
            if (url == file || url.isParentOf(file)) {
                request(file);
                break;
            }
        }
    }
}

void DocumentInfo::setWebIconsEnabled(bool enabled)
{
    if (enabled == m_webIconsEnabled) {
        return;
    }
    m_webIconsEnabled = enabled;
    const QList<QUrl> urls = m_known.keys();
    for (const QUrl &url : urls) {
        if (isWebLink(url)) {
            request(url);
        }
    }
}

bool DocumentInfo::isWebLink(const QUrl &url)
{
    return url.scheme() == QLatin1String("http") || url.scheme() == QLatin1String("https");
}

void DocumentInfo::done(const QUrl &url)
{
    m_pending.remove(url);
    if (m_askAgain.remove(url)) {
        request(url);
    }
}

void DocumentInfo::learnt(const QUrl &url, Info info)
{
    Entry &entry = m_known[url];
    const bool same = entry.age.isValid() && entry.info == info;
    entry.info = std::move(info);
    entry.age.start();
    bound(url);
    if (!same) {
        // Said later, never while asked: known() runs inside the
        // favourites' filter and the grids' data(), and a change said then
        // made the favourites refilter inside their own filter - a web link
        // showed twice, or not at all (#243). An answer can come at once (a
        // cached favicon, a web link without icons).
        QMetaObject::invokeMethod(
            this,
            [this, url]() {
                Q_EMIT changed(url);
            },
            Qt::QueuedConnection);
    }
    done(url);
}

DocumentInfo::Desktop DocumentInfo::readDesktop(const QString &path)
{
    Desktop desktop;
    const KDesktopFile file(path);
    const QString type = file.readType();
    if (type == QLatin1String("Application")) {
        desktop.kind = Desktop::Application;
    } else if (type == QLatin1String("Link")) {
        desktop.kind = Desktop::Link;
        desktop.link = QUrl::fromUserInput(file.readUrl());
    }
    desktop.name = file.readName();
    desktop.icon = file.readIcon();
    desktop.trusted = KDesktopFile::isAuthorizedDesktopFile(path);
    return desktop;
}

void DocumentInfo::bound(const QUrl &keep)
{
    while (m_known.size() > kMaxKnown) {
        auto oldest = m_known.end();
        for (auto it = m_known.begin(); it != m_known.end(); ++it) {
            if (it.key() != keep && (oldest == m_known.end() || it->age.elapsed() > oldest->age.elapsed())) {
                oldest = it;
            }
        }
        if (oldest == m_known.end()) {
            return;
        }
        m_known.erase(oldest);
    }
}

std::optional<DocumentInfo::Info> DocumentInfo::known(const QUrl &url)
{
    const auto it = m_known.constFind(url);
    if (it == m_known.constEnd()) {
        request(url);
        return std::nullopt;
    }
    if (it->age.elapsed() > (isWebLink(url) ? kWebFreshMs : kFreshMs)) {
        request(url);
    }
    return it->info;
}

void DocumentInfo::revalidate(const QList<QUrl> &urls)
{
    for (const QUrl &url : urls) {
        // Files only: a web link's favicon is not news on every open.
        if (isWebLink(url)) {
            continue;
        }
        if (m_pending.contains(url)) {
            m_askAgain.insert(url);
        } else {
            request(url);
        }
    }
}

void DocumentInfo::request(const QUrl &url)
{
    if (m_pending.contains(url)) {
        return;
    }
    m_pending.insert(url);
    if (isWebLink(url)) {
        // A web link (#243): not stat'ed - that would ask the server on
        // every read - but its icon learnt, as large as the site offers
        // one (WebIcons: two well-known files, never the page).
        if (!m_webIconsEnabled) {
            learnt(url, Info{}); // no request: the system's browser icon
            return;
        }
        m_webIcons.request(url, [this, url](const QString &icon) {
            Info info;
            // Switched off while it was on its way: not shown.
            info.icon = m_webIconsEnabled ? icon : QString();
            learnt(url, std::move(info));
        });
        return;
    }
    auto *job = KIO::stat(url, KIO::StatJob::SourceSide, KIO::StatBasic | KIO::StatMimeType, KIO::HideProgressInfo);
    connect(job, &KJob::result, this, [this, url, job]() {
        Info info;
        // A file that is gone is a dead favourite; any other error says
        // nothing about it - keep what was known, and that it was asked:
        // forgotten, every read asked KIO again (review 2026-12-21, A2).
        if (job->error() == KIO::ERR_DOES_NOT_EXIST) {
            info.exists = false;
        } else if (job->error()) {
            m_known[url].age.start();
            bound(url);
            done(url);
            return;
        } else {
            const KFileItem item(job->statResult(), url);
            info.icon = item.iconName();
            info.mimeType = item.mimetype();
            if (url.isLocalFile() && KDesktopFile::isDesktopFile(url.toLocalFile())) {
                // Read off the GUI thread, as the stat was: a .desktop file
                // on a dead mount must not block the launcher.
                // The worker never touches this object: its answer goes to
                // the application's thread, which checks this is still
                // there (review 2026-12-18: gone at shutdown, it was used).
                const QPointer<DocumentInfo> self(this);
                QThreadPool::globalInstance()->start([self, url, info]() mutable {
                    info.desktop = readDesktop(url.toLocalFile());
                    QMetaObject::invokeMethod(
                        QCoreApplication::instance(),
                        [self, url, info]() {
                            if (self) {
                                self->learnt(url, info);
                            }
                        },
                        Qt::QueuedConnection);
                });
                return;
            }
        }
        learnt(url, std::move(info));
    });
}
