/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "ui/iconshadow.h"

#include <QDir>
#include <QIcon>
#include <QPainter>
#include <QQuickWindow>
#include <QSGImageNode>
#include <QUrl>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <numeric>
#include <vector>

namespace
{
// How far the shadow reaches past the icon. The texture has a pixel for every
// logical one, whatever the screen's scale: stretched, a blur stays smooth.
constexpr int Reach = 16;

QIcon iconOf(const QVariant &source)
{
    if (source.userType() == QMetaType::QIcon) {
        return source.value<QIcon>();
    }
    const QString name = source.toString();
    if (name.isEmpty()) {
        return {};
    }
    if (QDir::isAbsolutePath(name)) {
        return QIcon(name);
    }
    const QUrl url(name);
    if (url.isLocalFile()) {
        return QIcon(url.toLocalFile());
    }
    // As Kirigami.Icon falls back.
    return QIcon::fromTheme(name, QIcon::fromTheme(QStringLiteral("unknown")));
}

using Plane = std::vector<float>;

/** A bell curve's weights, from -radius to radius, summing to one. */
std::vector<float> gaussian(qreal sigma)
{
    const int radius = int(std::ceil(sigma * 3));
    std::vector<float> kernel;
    for (int i = -radius; i <= radius; ++i) {
        kernel.push_back(float(std::exp(-(i * i) / (2 * sigma * sigma))));
    }
    const float sum = std::accumulate(kernel.begin(), kernel.end(), 0.0F);
    for (float &weight : kernel) {
        weight /= sum;
    }
    return kernel;
}

/** @p plane (@p side pixels square) blurred along its rows, and turned: twice
 *  over it is blurred both ways and stands as before. */
Plane blurredTurned(const Plane &plane, qsizetype side, const std::vector<float> &kernel)
{
    const qsizetype radius = std::ssize(kernel) / 2;
    const float *weights = kernel.data() + radius;
    Plane out(plane.size());
    for (qsizetype y = 0; y < side; ++y) {
        const float *row = plane.data() + y * side;
        for (qsizetype x = 0; x < side; ++x) {
            float sum = 0;
            for (qsizetype i = std::max(-radius, -x); i <= std::min(radius, side - 1 - x); ++i) {
                sum += weights[i] * row[x + i];
            }
            out.data()[x * side + y] = sum;
        }
    }
    return out;
}

/** @p image's shape as a shadow: dark at the edge, and a wide faint rest. */
QImage shadowOf(const QImage &image)
{
    const int side = image.width();
    Plane shape;
    for (int y = 0; y < side; ++y) {
        const auto *line = reinterpret_cast<const QRgb *>(image.constScanLine(y));
        std::transform(line, line + side, std::back_inserter(shape), [](QRgb pixel) {
            return float(qAlpha(pixel));
        });
    }
    const auto blurred = [&shape, side](qreal sigma) {
        const std::vector<float> kernel = gaussian(sigma);
        return blurredTurned(blurredTurned(shape, side, kernel), side, kernel);
    };
    const Plane edge = blurred(1);
    const Plane rest = blurred(4);
    QImage out(side, side, QImage::Format_Alpha8);
    auto edgeValue = edge.begin();
    auto restValue = rest.begin();
    for (int y = 0; y < side; ++y) {
        uchar *line = out.scanLine(y);
        for (int x = 0; x < side; ++x) {
            line[x] = uchar(qRound(0.4F * *edgeValue++ + 0.6F * *restValue++));
        }
    }
    return out;
}
}

IconShadow::IconShadow(QQuickItem *parent)
    : QQuickItem(parent)
{
    setFlag(ItemHasContents);
}

QVariant IconShadow::source() const
{
    return m_source;
}

void IconShadow::setSource(const QVariant &value)
{
    if (m_source == value) {
        return;
    }
    m_source = value;
    polish();
    Q_EMIT sourceChanged();
}

qreal IconShadow::iconSize() const
{
    return m_iconSize;
}

void IconShadow::setIconSize(qreal size)
{
    if (m_iconSize == size) {
        return;
    }
    m_iconSize = size;
    polish();
    Q_EMIT iconSizeChanged();
}

void IconShadow::itemChange(ItemChange change, const ItemChangeData &data)
{
    if (change == ItemDevicePixelRatioHasChanged || change == ItemSceneChange) {
        polish();
    }
    QQuickItem::itemChange(change, data);
}

void IconShadow::updatePolish()
{
    m_image = QImage();
    m_imageChanged = true;
    update();
    const QIcon icon = iconOf(m_source);
    if (icon.isNull() || m_iconSize <= 0 || !window()) {
        return;
    }
    const int side = int(std::ceil(m_iconSize)) + 2 * Reach;
    QImage shape(side, side, QImage::Format_ARGB32_Premultiplied);
    shape.fill(Qt::transparent);
    // At the size the icon itself is drawn: a small size can be another
    // picture altogether.
    const QPixmap pixmap = icon.pixmap(QSizeF(m_iconSize, m_iconSize).toSize(), window()->effectiveDevicePixelRatio());
    const QSizeF drawn = pixmap.deviceIndependentSize();
    const QImage small = pixmap.toImage().scaled(drawn.toSize().expandedTo(QSize(1, 1)), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    QPainter painter(&shape);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.drawImage(QRectF(QPointF((side - drawn.width()) / 2, (side - drawn.height()) / 2), drawn), small, QRectF(QPointF(), QSizeF(small.size())));
    painter.end();
    m_image = shadowOf(shape);
}

QSGNode *IconShadow::updatePaintNode(QSGNode *node, UpdatePaintNodeData *data)
{
    Q_UNUSED(data)
    if (m_image.isNull()) {
        delete node;
        return nullptr;
    }
    auto *image = static_cast<QSGImageNode *>(node);
    if (!image) {
        image = window()->createImageNode();
        image->setOwnsTexture(true);
        image->setFiltering(QSGTexture::Linear);
        m_imageChanged = true;
    }
    if (m_imageChanged) {
        image->setTexture(window()->createTextureFromImage(m_image.convertToFormat(QImage::Format_ARGB32_Premultiplied), QQuickWindow::TextureCanUseAtlas));
        image->setSourceRect(QRectF(QPointF(), QSizeF(m_image.size())));
        m_imageChanged = false;
    }
    const QSizeF size = QSizeF(m_image.size());
    image->setRect(QRectF(QPointF((width() - size.width()) / 2, (height() - size.height()) / 2), size));
    return image;
}
