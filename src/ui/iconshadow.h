/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QImage>
#include <QQuickItem>
#include <QVariant>
#include <QtQmlIntegration/qqmlintegration.h>

/**
 * An icon's soft drop shadow: its shape in black, blurred once into a small
 * texture. Laid under the icon, at its place and size; the shadow reaches past
 * the item's edges. How strong it is, is the item's opacity.
 *
 * In place of a MultiEffect per icon, which kept several textures and render
 * passes for each (measured 2026-12-21: 16 MB with the launcher open). The blur
 * is matched to that effect's (shadowBlur 0.45).
 */
class IconShadow : public QQuickItem
{
    Q_OBJECT
    QML_ELEMENT
    /** As Kirigami.Icon.source: a name, a file or a QIcon. */
    Q_PROPERTY(QVariant source READ source WRITE setSource NOTIFY sourceChanged)
    /** The size the icon is drawn at. */
    Q_PROPERTY(qreal iconSize READ iconSize WRITE setIconSize NOTIFY iconSizeChanged)

public:
    explicit IconShadow(QQuickItem *parent = nullptr);

    [[nodiscard]] QVariant source() const;
    void setSource(const QVariant &value);
    [[nodiscard]] qreal iconSize() const;
    void setIconSize(qreal size);

Q_SIGNALS:
    void sourceChanged();
    void iconSizeChanged();

protected:
    QSGNode *updatePaintNode(QSGNode *node, UpdatePaintNodeData *data) override;
    void updatePolish() override;
    void itemChange(ItemChange change, const ItemChangeData &data) override;

private:
    QVariant m_source;
    qreal m_iconSize = 0;
    // Its alpha alone; kept, for the scene graph is let go and built again.
    QImage m_image;
    bool m_imageChanged = false;
};
