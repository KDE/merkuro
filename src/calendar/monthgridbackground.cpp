// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

#include "monthgridbackground.h"

#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QSGSimpleRectNode>
#include <QSGVertexColorMaterial>

#include <algorithm>
#include <cmath>

MonthGridBackground::MonthGridBackground(QQuickItem *parent)
    : QQuickItem(parent)
{
    setFlag(ItemHasContents);
    connect(this, &MonthGridBackground::cellsChanged, this, &QQuickItem::update);
}

HolidayModel *MonthGridBackground::holidayModel() const
{
    return m_holidayModel;
}

void MonthGridBackground::setHolidayModel(HolidayModel *holidayModel)
{
    if (m_holidayModel == holidayModel) {
        return;
    }
    if (m_holidayModel) {
        disconnect(m_holidayModel, nullptr, this, nullptr);
    }
    m_holidayModel = holidayModel;
    if (m_holidayModel) {
        connect(m_holidayModel, &HolidayModel::holidaysChanged, this, &QQuickItem::update);
    }
    Q_EMIT cellsChanged();
}

int MonthGridBackground::cellAt(qreal x, qreal y) const
{
    const qreal columnWidth = m_cellWidth + m_spacing;
    const qreal rowHeight = m_cellHeight + m_spacing;
    if (m_rows <= 0 || m_columns <= 0 || columnWidth <= 0 || rowHeight <= 0) {
        return -1;
    }
    const int column = std::clamp(int(std::floor(x / columnWidth)), 0, m_columns - 1);
    const int row = std::clamp(int(std::floor(y / rowHeight)), 0, m_rows - 1);
    return row * m_columns + column;
}

QRectF MonthGridBackground::cellRect(int cell) const
{
    if (cell < 0 || cell >= m_rows * m_columns) {
        return {};
    }
    return {(cell % m_columns) * (m_cellWidth + m_spacing), (cell / m_columns) * (m_cellHeight + m_spacing), m_cellWidth, m_cellHeight};
}

Merkuro::KDateTime MonthGridBackground::dateAt(int cell) const
{
    return m_startDate.addDays(cell);
}

QColor MonthGridBackground::cellColor(int cell) const
{
    const auto dateTime = dateAt(cell);
    if (m_holidayModel && m_holidayModel->isHoliday(dateTime)) {
        return m_holidayColor;
    }
    if (cell == m_dropCell) {
        return m_dropColor;
    }
    if (dateTime.date() == m_currentDate.date()) {
        return m_todayColor;
    }
    return dateTime.date().month() == m_month ? m_color : m_otherMonthColor;
}

QSGNode *MonthGridBackground::updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *)
{
    const int cells = m_rows * m_columns;
    if (cells <= 0 || m_cellWidth <= 0 || m_cellHeight <= 0) {
        delete oldNode;
        return nullptr;
    }

    // The software renderer only supports built-in scene graph primitives.
    if (window()->rendererInterface()->graphicsApi() == QSGRendererInterface::Software) {
        if (!oldNode) {
            oldNode = new QSGNode;
        }
        while (oldNode->childCount() < cells) {
            oldNode->appendChildNode(new QSGSimpleRectNode);
        }
        while (oldNode->childCount() > cells) {
            delete oldNode->lastChild();
        }
        auto child = oldNode->firstChild();
        for (int cell = 0; cell < cells; ++cell) {
            auto rect = static_cast<QSGSimpleRectNode *>(child);
            rect->setRect(cellRect(cell));
            rect->setColor(cellColor(cell));
            child = child->nextSibling();
        }
        return oldNode;
    }

    auto node = static_cast<QSGGeometryNode *>(oldNode);
    if (!node) {
        node = new QSGGeometryNode;
        auto geometry = new QSGGeometry(QSGGeometry::defaultAttributes_ColoredPoint2D(), 0);
        geometry->setDrawingMode(QSGGeometry::DrawTriangles);
        node->setGeometry(geometry);
        node->setMaterial(new QSGVertexColorMaterial);
        node->setFlags(QSGNode::OwnsGeometry | QSGNode::OwnsMaterial);
    }

    auto geometry = node->geometry();
    if (geometry->vertexCount() != cells * 6) {
        geometry->allocate(cells * 6);
    }
    auto vertices = geometry->vertexDataAsColoredPoint2D();
    for (int cell = 0; cell < cells; ++cell) {
        const auto rect = cellRect(cell);
        // The material expects premultiplied colors
        const QRgb color = qPremultiply(cellColor(cell).rgba());
        const auto set = [color](QSGGeometry::ColoredPoint2D &vertex, const QPointF &point) {
            vertex.set(point.x(), point.y(), qRed(color), qGreen(color), qBlue(color), qAlpha(color));
        };
        set(vertices[0], rect.topLeft());
        set(vertices[1], rect.topRight());
        set(vertices[2], rect.bottomLeft());
        vertices[3] = vertices[2];
        vertices[4] = vertices[1];
        set(vertices[5], rect.bottomRight());
        vertices += 6;
    }
    node->markDirty(QSGNode::DirtyGeometry);
    return node;
}

#include "moc_monthgridbackground.cpp"
