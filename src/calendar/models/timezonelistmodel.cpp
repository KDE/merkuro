// SPDX-FileCopyrightText: 2021 Claudio Cambra <claudio.cambra@gmail.com>
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "timezonelistmodel.h"
#include "merkuro_calendar_debug.h"
#include <KLocalizedString>
#include <QByteArray>
#include <QMetaEnum>
#include <QTimeZone>
using namespace Qt::Literals::StringLiterals;
TimeZoneListModel::TimeZoneListModel(QObject *parent)
    : QAbstractListModel(parent)
{
    // Reimplementation of IncidenceEditorPage's KTimeZoneComboBox
    // Read all system time zones
    const QList<QByteArray> lstTimeZoneIds = QTimeZone::availableTimeZoneIds();
    m_timeZones.reserve(lstTimeZoneIds.count());

    std::copy(lstTimeZoneIds.begin(), lstTimeZoneIds.end(), std::back_inserter(m_timeZones));
    std::sort(m_timeZones.begin(), m_timeZones.end()); // clazy:exclude=detaching-member

    // The system zone ID can be empty in containers.
    const auto systemZoneId = QTimeZone::systemTimeZoneId();
    const auto localTimeZoneId = systemZoneId.isEmpty() ? QTimeZone::systemTimeZone().id() : systemZoneId;

    m_timeZones.removeAll(localTimeZoneId);
    m_timeZones.removeAll("UTC");
    if (localTimeZoneId != "UTC") {
        m_timeZones.prepend("UTC");
    }
    m_timeZones.prepend("Floating");
    m_timeZones.prepend(localTimeZoneId);
}

QVariant TimeZoneListModel::data(const QModelIndex &idx, int role) const
{
    if (!hasIndex(idx.row(), idx.column())) {
        return {};
    }
    auto timeZone = m_timeZones[idx.row()];
    switch (role) {
    case Qt::DisplayRole:
        return i18n(timeZone.replace('_', ' ').constData());
    case IdRole:
        return QString::fromUtf8(timeZone);
    default:
        qCWarning(MERKURO_CALENDAR_LOG) << "Unknown role for timezone:" << QMetaEnum::fromType<Roles>().valueToKey(role);
        return {};
    }
}

QHash<int, QByteArray> TimeZoneListModel::roleNames() const
{
    return {
        {Qt::DisplayRole, "displayName"_ba},
        {IdRole, "id"_ba},
    };
}

int TimeZoneListModel::rowCount(const QModelIndex &) const
{
    return m_timeZones.length();
}

int TimeZoneListModel::getTimeZoneRow(const QByteArray &timeZone)
{
    for (int i = 0; i < rowCount(); i++) {
        QModelIndex idx = index(i, 0);
        QVariant idRoleValue = idx.data(IdRole).toByteArray();

        if (idRoleValue == timeZone)
            return i;
    }

    return 0;
}

QByteArray TimeZoneListModel::zoneIdAtRow(int row) const
{
    const QModelIndex idx = index(row, 0);
    return idx.isValid() ? idx.data(IdRole).toByteArray() : QByteArray();
}

QString TimeZoneListModel::displayNameForZone(const QByteArray &timeZone)
{
    // Show the local zone for floating dates.
    return index(getTimeZoneRow(timeZone), 0).data(Qt::DisplayRole).toString();
}

#include "moc_timezonelistmodel.cpp"
