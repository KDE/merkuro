// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

#pragma once

#include "models/holidaymodel.h"
#include <QColor>
#include <QPointer>
#include <QQuickItem>
#include <merkurokdatetime.h>
#include <qqmlintegration.h>

/*!
 * \brief Paints the background of all days of a month grid with one scene graph node.
 */
class MonthGridBackground : public QQuickItem
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(Merkuro::KDateTime startDate MEMBER m_startDate NOTIFY cellsChanged REQUIRED)
    Q_PROPERTY(Merkuro::KDateTime currentDate MEMBER m_currentDate NOTIFY cellsChanged REQUIRED)
    // From 1 to 12
    Q_PROPERTY(int month MEMBER m_month NOTIFY cellsChanged REQUIRED)
    Q_PROPERTY(int rows MEMBER m_rows NOTIFY cellsChanged REQUIRED)
    Q_PROPERTY(int columns MEMBER m_columns NOTIFY cellsChanged REQUIRED)
    Q_PROPERTY(qreal cellWidth MEMBER m_cellWidth NOTIFY cellsChanged REQUIRED)
    Q_PROPERTY(qreal cellHeight MEMBER m_cellHeight NOTIFY cellsChanged REQUIRED)
    Q_PROPERTY(qreal spacing MEMBER m_spacing NOTIFY cellsChanged REQUIRED)
    // Holidays are not highlighted when null
    Q_PROPERTY(HolidayModel *holidayModel READ holidayModel WRITE setHolidayModel NOTIFY cellsChanged)
    // The cell an incidence is dragged over, or -1
    Q_PROPERTY(int dropCell MEMBER m_dropCell NOTIFY cellsChanged)

    Q_PROPERTY(QColor color MEMBER m_color NOTIFY cellsChanged REQUIRED)
    Q_PROPERTY(QColor otherMonthColor MEMBER m_otherMonthColor NOTIFY cellsChanged REQUIRED)
    Q_PROPERTY(QColor todayColor MEMBER m_todayColor NOTIFY cellsChanged REQUIRED)
    Q_PROPERTY(QColor holidayColor MEMBER m_holidayColor NOTIFY cellsChanged REQUIRED)
    Q_PROPERTY(QColor dropColor MEMBER m_dropColor NOTIFY cellsChanged REQUIRED)

public:
    explicit MonthGridBackground(QQuickItem *parent = nullptr);

    [[nodiscard]] HolidayModel *holidayModel() const;
    void setHolidayModel(HolidayModel *holidayModel);

    /*!
     * Returns the cell at \a x and \a y, clamped to the grid. The spacing belongs to the cell before it.
     */
    Q_INVOKABLE int cellAt(qreal x, qreal y) const;
    Q_INVOKABLE QRectF cellRect(int cell) const;
    Q_INVOKABLE Merkuro::KDateTime dateAt(int cell) const;

Q_SIGNALS:
    void cellsChanged();

protected:
    QSGNode *updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *) override;

private:
    [[nodiscard]] QColor cellColor(int cell) const;

    Merkuro::KDateTime m_startDate;
    Merkuro::KDateTime m_currentDate;
    int m_month = 0;
    int m_rows = 0;
    int m_columns = 0;
    qreal m_cellWidth = 0;
    qreal m_cellHeight = 0;
    qreal m_spacing = 0;
    QPointer<HolidayModel> m_holidayModel;
    int m_dropCell = -1;
    QColor m_color;
    QColor m_otherMonthColor;
    QColor m_todayColor;
    QColor m_holidayColor;
    QColor m_dropColor;
};
