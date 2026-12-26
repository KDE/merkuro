// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <QColor>
#include <QQuickItem>
#include <qqmlintegration.h>

class HourlyGridBackground : public QQuickItem
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(qreal hourHeight MEMBER m_hourHeight NOTIFY hourHeightChanged REQUIRED)
    Q_PROPERTY(qreal gridLineWidth MEMBER m_gridLineWidth NOTIFY gridLineWidthChanged REQUIRED)
    Q_PROPERTY(QColor color MEMBER m_color NOTIFY colorChanged REQUIRED)

public:
    explicit HourlyGridBackground(QQuickItem *parent = nullptr);

Q_SIGNALS:
    void hourHeightChanged();
    void gridLineWidthChanged();
    void colorChanged();

protected:
    QSGNode *updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *) override;

private:
    qreal m_hourHeight = 0;
    qreal m_gridLineWidth = 0;
    QColor m_color;
};
