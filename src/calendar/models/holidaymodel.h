// SPDX-FileCopyrightText: 2025 Shubham Shinde <shubshinde8381@gmail.com>
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <KHolidays/HolidayRegion>
#include <QDate>
#include <QHash>
#include <QObject>
#include <QSet>
#include <merkurokdatetime.h>
#include <qqmlintegration.h>

class HolidayModel : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(QStringList holidayRegions READ holidayRegions WRITE setHolidayRegions NOTIFY holidayRegionsChanged)

    // Bindings calling isHoliday() or holidayNames() read it to update when holidays are loaded
    Q_PROPERTY(int revision READ revision NOTIFY holidaysChanged)

public:
    explicit HolidayModel(QObject *parent = nullptr);

    Q_INVOKABLE void loadDateRange(const Merkuro::KDateTime &start, int days);
    Q_INVOKABLE bool isHoliday(const Merkuro::KDateTime &date) const;
    Q_INVOKABLE QStringList holidayNames(const Merkuro::KDateTime &date) const;

    [[nodiscard]] QStringList holidayRegions() const;
    void setHolidayRegions(const QStringList &holidayRegions);

    [[nodiscard]] int revision() const;

Q_SIGNALS:
    void holidayRegionsChanged();
    void holidaysChanged();

private:
    bool loadYear(int year);

    QStringList m_holidayRegions;
    QHash<QDate, QStringList> m_holidays;
    QSet<int> m_loadedYears;
    int m_revision = 0;
};
