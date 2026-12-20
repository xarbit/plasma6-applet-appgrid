/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "favorites/webicons.h"

#include <KIO/TransferJob>

#include <QBuffer>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <QPointer>
#include <QSaveFile>
#include <QStandardPaths>
#include <QThreadPool>

#include <memory>

namespace
{
// The well-known icon files, best first.
const QStringList kCandidates{QStringLiteral("/apple-touch-icon.png"), QStringLiteral("/favicon.ico")};
// As long as KIO keeps a favicon.
constexpr qint64 kFreshSecs = qint64(7) * 24 * 3600;
// A decoded icon may take this much memory, no more (a crafted file that
// claims a huge size is refused before it is decoded).
constexpr int kAllocationLimitMb = 16;

QUrl siteOf(const QUrl &url)
{
    QUrl site;
    site.setScheme(url.scheme());
    site.setHost(url.host());
    site.setPort(url.port());
    return site;
}
}

QString WebIcons::cachePath(const QUrl &url)
{
    // The host as ASCII (an IDN as punycode), anything but [a-z0-9.-] made
    // '_' - an IPv6 address's colons, a port's - so it is one file name.
    QString name = QString::fromLatin1(url.host(QUrl::FullyEncoded).toLatin1());
    if (url.port() > 0) {
        name += QLatin1Char('_') + QString::number(url.port());
    }
    for (QChar &c : name) {
        if (!(c.isLetterOrNumber() || c == QLatin1Char('.') || c == QLatin1Char('-')) || c.unicode() > 127) {
            c = QLatin1Char('_');
        }
    }
    return QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/webicons/") + url.scheme() + QLatin1Char('_') + name
        + QStringLiteral(".png");
}

QImage WebIcons::decode(const QByteArray &data)
{
    // Only these decoders see a site's bytes; no format is guessed from
    // them.
    for (const char *format : {"png", "ico"}) {
        QBuffer buffer;
        buffer.setData(data);
        buffer.open(QIODevice::ReadOnly);
        QImageReader reader(&buffer, format);
        reader.setAutoDetectImageFormat(false);
        reader.setAllocationLimit(kAllocationLimitMb);
        if (!reader.canRead()) {
            continue;
        }
        const QImage best = bestFrame(reader);
        if (!best.isNull()) {
            return best;
        }
    }
    return {};
}

QImage WebIcons::bestFrame(QImageReader &reader)
{
    // The largest frame (a .ico holds several), up to kMaxSide.
    QImage best;
    const int frames = std::max(1, reader.imageCount());
    for (int i = 0; i < frames; ++i) {
        if (i > 0 && !reader.jumpToNextImage()) {
            break;
        }
        const QImage frame = reader.read();
        if (frame.isNull()) {
            continue;
        }
        // A frame that fits beats one that does not; among those that fit
        // the largest wins, among those that do not the smallest.
        const auto fits = [](const QImage &image) {
            return image.width() <= kMaxSide && image.height() <= kMaxSide;
        };
        const qint64 area = qint64(frame.width()) * frame.height();
        const qint64 bestArea = qint64(best.width()) * best.height();
        const bool better =
            best.isNull() || (fits(frame) && !fits(best)) || (fits(frame) && fits(best) && area > bestArea) || (!fits(frame) && !fits(best) && area < bestArea);
        if (better) {
            best = frame;
        }
    }
    if (!best.isNull() && (best.width() > kMaxSide || best.height() > kMaxSide)) {
        best = best.scaled(kMaxSide, kMaxSide, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    return best;
}

void WebIcons::request(const QUrl &url, const std::function<void(const QString &)> &done)
{
    const QUrl site = siteOf(url);
    const QString path = cachePath(site);
    const QFileInfo cached(path);
    if (cached.exists() && cached.lastModified().secsTo(QDateTime::currentDateTime()) < kFreshSecs) {
        done(path);
        return;
    }
    if (m_failed.contains(site)) {
        done(cached.exists() ? path : QString());
        return;
    }
    auto &waiting = m_waiting[site];
    waiting.append(done);
    if (waiting.size() == 1) {
        fetch(site, 0);
    }
}

void WebIcons::fetch(const QUrl &site, int index)
{
    if (index >= kCandidates.size()) {
        m_failed.insert(site);
        const QString stale = cachePath(site);
        finish(site, QFileInfo::exists(stale) ? stale : QString());
        return;
    }
    QUrl url = site;
    url.setPath(kCandidates.at(index));
    auto data = std::make_shared<QByteArray>();
    KIO::TransferJob *job = KIO::get(url, KIO::NoReload, KIO::HideProgressInfo);
    // A background fetch tells the site nothing and asks the user nothing:
    // no cookies, no credentials dialog on a 401, an error page is an
    // error (as KIO's own favicon job has it; review 2026-12-18).
    job->addMetaData(QStringLiteral("cookies"), QStringLiteral("none"));
    job->addMetaData(QStringLiteral("no-www-auth"), QStringLiteral("true"));
    job->addMetaData(QStringLiteral("errorPage"), QStringLiteral("false"));
    // Redirected, to http(s) only - not to a local file or a handler's
    // scheme.
    connect(job, &KIO::TransferJob::redirection, this, [job](KIO::Job *, const QUrl &to) {
        if (to.scheme() != QLatin1String("http") && to.scheme() != QLatin1String("https")) {
            job->kill(KJob::EmitResult);
        }
    });
    connect(job, &KIO::TransferJob::data, this, [job, data](KIO::Job *, const QByteArray &chunk) {
        if (data->size() + chunk.size() > kMaxBytes) {
            job->kill(KJob::EmitResult); // too big for an icon
            return;
        }
        data->append(chunk);
    });
    connect(job, &KJob::result, this, [this, site, index, job, data]() {
        // An error page (a 404 as HTML) is no image: decoding it fails, next.
        if (job->error() || data->isEmpty()) {
            fetch(site, index + 1);
            return;
        }
        // Decoded off the GUI thread: the bytes are the site's.
        const QString path = cachePath(site);
        // The worker never touches this object: its answer goes to the
        // application's thread, which checks this is still there.
        const QPointer<WebIcons> self(this);
        QThreadPool::globalInstance()->start([self, site, index, data, path]() {
            const QImage image = decode(*data);
            bool saved = false;
            if (!image.isNull()) {
                QDir().mkpath(QFileInfo(path).absolutePath());
                QSaveFile file(path);
                saved = file.open(QIODevice::WriteOnly) && image.save(&file, "PNG") && file.commit();
            }
            QMetaObject::invokeMethod(
                QCoreApplication::instance(),
                [self, site, index, saved, path]() {
                    if (!self) {
                        return;
                    }
                    if (saved) {
                        self->finish(site, path);
                    } else {
                        self->fetch(site, index + 1);
                    }
                },
                Qt::QueuedConnection);
        });
    });
}

void WebIcons::finish(const QUrl &site, const QString &path)
{
    const QList<std::function<void(const QString &)>> waiting = m_waiting.take(site);
    for (const auto &done : waiting) {
        done(path);
    }
}
