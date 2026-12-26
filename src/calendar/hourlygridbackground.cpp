// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "hourlygridbackground.h"

#include <QQuickWindow>
#include <QSGFlatColorMaterial>
#include <QSGRendererInterface>
#include <QSGSimpleRectNode>

namespace
{
constexpr int hoursPerDay = 24;
}

HourlyGridBackground::HourlyGridBackground(QQuickItem *parent)
    : QQuickItem(parent)
{
    setFlag(ItemHasContents);
    connect(this, &HourlyGridBackground::hourHeightChanged, this, &QQuickItem::update);
    connect(this, &HourlyGridBackground::gridLineWidthChanged, this, &QQuickItem::update);
    connect(this, &HourlyGridBackground::colorChanged, this, &QQuickItem::update);
}

QSGNode *HourlyGridBackground::updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *)
{
    const auto band = [this](int hour) {
        return QRectF(0, hour * (m_hourHeight + m_gridLineWidth), width(), m_hourHeight);
    };

    // The software renderer only supports built-in scene graph primitives.
    if (window()->rendererInterface()->graphicsApi() == QSGRendererInterface::Software) {
        if (!oldNode) {
            oldNode = new QSGNode;
            for (int hour = 0; hour < hoursPerDay; ++hour) {
                oldNode->appendChildNode(new QSGSimpleRectNode);
            }
        }
        auto child = oldNode->firstChild();
        for (int hour = 0; hour < hoursPerDay; ++hour) {
            auto rect = static_cast<QSGSimpleRectNode *>(child);
            rect->setRect(band(hour));
            rect->setColor(m_color);
            child = child->nextSibling();
        }
        return oldNode;
    }

    auto node = static_cast<QSGGeometryNode *>(oldNode);
    if (!node) {
        node = new QSGGeometryNode;
        auto geometry = new QSGGeometry(QSGGeometry::defaultAttributes_Point2D(), hoursPerDay * 6);
        geometry->setDrawingMode(QSGGeometry::DrawTriangles);
        node->setGeometry(geometry);
        node->setMaterial(new QSGFlatColorMaterial);
        node->setFlags(QSGNode::OwnsGeometry | QSGNode::OwnsMaterial);
    }

    auto vertices = node->geometry()->vertexDataAsPoint2D();
    for (int hour = 0; hour < hoursPerDay; ++hour) {
        const auto rect = band(hour);
        vertices[0].set(0, rect.top());
        vertices[1].set(rect.right(), rect.top());
        vertices[2].set(0, rect.bottom());
        vertices[3] = vertices[2];
        vertices[4] = vertices[1];
        vertices[5].set(rect.right(), rect.bottom());
        vertices += 6;
    }
    static_cast<QSGFlatColorMaterial *>(node->material())->setColor(m_color);
    node->markDirty(QSGNode::DirtyGeometry | QSGNode::DirtyMaterial);
    return node;
}
