// SPDX-FileCopyrightText: 2025 Shubham Shinde <shubshinde8381@gmail.com>
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "holidaymodel.h"
#include <QLocale>

using namespace Qt::StringLiterals;

HolidayModel::HolidayModel(QObject *parent)
    : QObject(parent)
{
}

QStringList HolidayModel::holidayRegions() const
{
    return m_holidayRegions;
}

void HolidayModel::setHolidayRegions(const QStringList &holidayRegions)
{
    QStringList regions = holidayRegions;
    if (regions.isEmpty()) {
        const QLocale locale = QLocale::system();
        const QString country = locale.name().split(u'_').last().toUpper();
        const QString language = locale.name().split(u'_').constFirst().toLower();

        const QString region = KHolidays::HolidayRegion::defaultRegionCode(country, language);
        if (KHolidays::HolidayRegion::isValid(region)) {
            regions = {region};
        }
    }
    if (m_holidayRegions == regions) {
        return;
    }
    m_holidayRegions = regions;
    Q_EMIT holidayRegionsChanged();

    const auto loadedYears = m_loadedYears;
    m_holidays.clear();
    for (const int year : loadedYears) {
        loadYear(year);
    }
    ++m_revision;
    Q_EMIT holidaysChanged();
}

void HolidayModel::loadDateRange(const Merkuro::KDateTime &startDate, int days)
{
    if (days <= 0) {
        return;
    }

    const QDate start = startDate.date();
    const QDate end = start.addDays(days);

    bool changed = false;
    for (int year = start.year(); year <= end.year(); ++year) {
        if (m_loadedYears.contains(year)) {
            continue;
        }
        m_loadedYears.insert(year);
        changed |= loadYear(year);
    }

    if (changed) {
        ++m_revision;
        Q_EMIT holidaysChanged();
    }
}

bool HolidayModel::loadYear(int year)
{
    bool changed = false;
    for (const auto &regionCode : std::as_const(m_holidayRegions)) {
        const KHolidays::HolidayRegion region(regionCode);
        const auto holidays = region.rawHolidays(QDate(year, 1, 1), QDate(year, 12, 31));
        for (const auto &holiday : holidays) {
            if (holiday.dayType() != KHolidays::Holiday::NonWorkday) {
                continue;
            }

            QStringList &names = m_holidays[holiday.observedStartDate()];
            if (!names.contains(holiday.name())) {
                names.append(holiday.name());
                changed = true;
            }
        }
    }
    return changed;
}

bool HolidayModel::isHoliday(const Merkuro::KDateTime &date) const
{
    return m_holidays.contains(date.date());
}

QStringList HolidayModel::holidayNames(const Merkuro::KDateTime &date) const
{
    return m_holidays.value(date.date());
}

int HolidayModel::revision() const
{
    return m_revision;
}

#include "moc_holidaymodel.cpp"
