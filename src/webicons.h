/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QByteArray>
#include <QHash>
#include <QImage>
#include <QImageReader>
#include <QList>
#include <QObject>
#include <QSet>
#include <QString>
#include <QUrl>

#include <functional>

/**
 * @brief The icon of a web link (#243), as large as the site offers one.
 *
 * KIO's favicon job scales every icon to 16x16, too small for a launcher
 * tile. This asks the site for two well-known files and nothing else - not
 * the page, whose HTML would have to be fetched and parsed:
 *  1. /apple-touch-icon.png (usually 180x180),
 *  2. /favicon.ico, its largest frame,
 * through KIO (proxy and settings as every KDE app has them), each at most
 * kMaxBytes, decoded off the GUI thread with a bounded allocation, by the
 * PNG and ICO decoders only - never whichever image plugin the bytes claim
 * (a TGA, PSD, HEIF or RAW decoder fed a site's data) - at most kMaxSide
 * pixels a side. The result is a PNG in AppGrid's cache, kept a
 * week as KIO keeps favicons; a site with neither is asked again in the next
 * session only.
 */
class WebIcons : public QObject
{
    Q_OBJECT

public:
    static constexpr qint64 kMaxBytes = qint64(256) * 1024;
    static constexpr int kMaxSide = 256;

    /** The icon file of @p url's site: @p done gets its local path, or an
     *  empty string when it has none. At once from the cache, else later. */
    void request(const QUrl &url, const std::function<void(const QString &)> &done);

    /** The best image in @p data - the largest frame up to kMaxSide, scaled
     *  down if larger - read as PNG or ICO only, else a null image
     *  (blocking: off the GUI thread). */
    [[nodiscard]] static QImage decode(const QByteArray &data);
    [[nodiscard]] static QImage bestFrame(QImageReader &reader);
    /** Where @p url's site's icon is cached. */
    [[nodiscard]] static QString cachePath(const QUrl &url);

private:
    // Try candidate @p index of the site's well-known icon files.
    void fetch(const QUrl &site, int index);
    void finish(const QUrl &site, const QString &path);

    QHash<QUrl, QList<std::function<void(const QString &)>>> m_waiting;
    QSet<QUrl> m_failed;
};
