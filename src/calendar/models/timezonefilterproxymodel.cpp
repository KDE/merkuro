// SPDX-FileCopyrightText: 2026 Christian McHugh
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "timezonefilterproxymodel.h"
#include "timezonelistmodel.h"

#include <QLocale>
#include <QTimeZone>

TimeZoneFilterProxyModel::TimeZoneFilterProxyModel(QObject *parent)
    : QSortFilterProxyModel(parent)
{
    setDynamicSortFilter(true);
}

QString TimeZoneFilterProxyModel::filterText() const
{
    return m_filterText;
}

void TimeZoneFilterProxyModel::setFilterText(const QString &filterText)
{
    if (m_filterText == filterText) {
        return;
    }
    m_filterText = filterText;
    // Prefer exact zone IDs over partial matches.
    m_exactMatchOnly = false;
    const auto needle = m_filterText.trimmed();
    if (!needle.isEmpty() && sourceModel()) {
        for (int row = 0; row < sourceModel()->rowCount(); ++row) {
            const auto zoneId = sourceModel()->index(row, 0).data(TimeZoneListModel::IdRole).toByteArray();
            if (zoneId.compare(needle.toUtf8(), Qt::CaseInsensitive) == 0
                || QString::fromUtf8(zoneId).replace(u'_', u' ').compare(needle, Qt::CaseInsensitive) == 0) {
                m_exactMatchOnly = true;
                break;
            }
        }
    }
    invalidateRowsFilter();
    Q_EMIT filterTextChanged();
}

bool TimeZoneFilterProxyModel::filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const
{
    const auto needle = m_filterText.trimmed();
    if (needle.isEmpty()) {
        return true;
    }
    const QModelIndex idx = sourceModel()->index(sourceRow, 0, sourceParent);
    const auto zoneId = idx.data(TimeZoneListModel::IdRole).toByteArray();
    const auto displayName = QString::fromUtf8(zoneId).replace(u'_', u' ');
    if (m_exactMatchOnly) {
        return zoneId.compare(needle.toUtf8(), Qt::CaseInsensitive) == 0 || displayName.compare(needle, Qt::CaseInsensitive) == 0;
    }
    if (displayName.section(u'/', -1).startsWith(needle, Qt::CaseInsensitive) || displayName.contains(needle, Qt::CaseInsensitive)) {
        return true;
    }
    const QTimeZone zone(zoneId);
    return zone.isValid()
        && (QLocale::territoryToString(zone.territory()).contains(needle, Qt::CaseInsensitive) || zone.comment().contains(needle, Qt::CaseInsensitive));
}

int TimeZoneFilterProxyModel::getTimeZoneRow(const QByteArray &timeZone)
{
    for (int row = 0; row < rowCount(); ++row) {
        if (index(row, 0).data(TimeZoneListModel::IdRole).toByteArray() == timeZone) {
            return row;
        }
    }
    return 0;
}

QByteArray TimeZoneFilterProxyModel::zoneIdAtRow(int row) const
{
    const QModelIndex idx = index(row, 0);
    return idx.isValid() ? idx.data(TimeZoneListModel::IdRole).toByteArray() : QByteArray();
}

#include "moc_timezonefilterproxymodel.cpp"
