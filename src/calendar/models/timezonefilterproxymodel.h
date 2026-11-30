// SPDX-FileCopyrightText: 2026 Christian McHugh
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <QSortFilterProxyModel>
#include <qqmlintegration.h>

class TimeZoneFilterProxyModel : public QSortFilterProxyModel
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QString filterText READ filterText WRITE setFilterText NOTIFY filterTextChanged)

public:
    explicit TimeZoneFilterProxyModel(QObject *parent = nullptr);

    [[nodiscard]] QString filterText() const;
    void setFilterText(const QString &filterText);

    Q_INVOKABLE int getTimeZoneRow(const QByteArray &timeZone);
    Q_INVOKABLE QByteArray zoneIdAtRow(int row) const;

Q_SIGNALS:
    void filterTextChanged();

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;

private:
    QString m_filterText;
    bool m_exactMatchOnly = false;
};
