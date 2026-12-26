// SPDX-FileCopyrightText: 2026 Carl Schwan <carlschwan@kde.org>
// SPDX-License-Identifier: LGPL-2.0-or-later

#include "agendamodel.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QSet>
#include <QStringView>
#include <algorithm>
#include <array>
#include <utility>

using namespace Qt::Literals::StringLiterals;

AgendaModel::AgendaModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int AgendaModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

QVariant AgendaModel::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid | CheckIndexOption::ParentIsInvalid)) {
        return {};
    }
    const auto &row = m_rows.at(index.row());
    switch (role) {
    case DateKeyRole:
        return row.date.toString(Qt::ISODate);
    case PeriodStartDateRole:
        return QVariant::fromValue(Merkuro::KDateTime(row.date.startOfDay()));
    case IncidenceDataRole:
        return row.incidence;
    case EmptyRole:
        return row.incidence.isEmpty();
    case RowKeyRole:
        return row.key;
    default:
        return {};
    }
}

QHash<int, QByteArray> AgendaModel::roleNames() const
{
    return {{DateKeyRole, "dateKey"},
            {PeriodStartDateRole, "periodStartDate"},
            {IncidenceDataRole, "incidenceData"},
            {EmptyRole, "empty"},
            {RowKeyRole, "rowKey"}};
}

IncidenceOccurrenceModel *AgendaModel::sourceModel() const
{
    return m_source;
}

void AgendaModel::setSourceModel(IncidenceOccurrenceModel *model)
{
    if (m_source == model) {
        return;
    }
    if (m_source) {
        disconnect(m_source, nullptr, this, nullptr);
    }
    m_source = model;
    if (m_source) {
        connect(model, &IncidenceOccurrenceModel::loadingChanged, this, [this] {
            if (m_rebuildPending && !m_source->loading()) {
                rebuild();
            }
        });
        connect(model, &QAbstractItemModel::modelReset, this, &AgendaModel::rebuild);
        connect(model, &QAbstractItemModel::dataChanged, this, &AgendaModel::rebuild);
        connect(model, &QAbstractItemModel::rowsInserted, this, &AgendaModel::rebuild);
        connect(model, &QAbstractItemModel::rowsRemoved, this, &AgendaModel::rebuild);
        connect(model, &QAbstractItemModel::rowsMoved, this, &AgendaModel::rebuild);
        connect(model, &QAbstractItemModel::layoutChanged, this, &AgendaModel::rebuild);
        connect(model, &QObject::destroyed, this, [this] {
            m_source = nullptr;
            Q_EMIT sourceModelChanged();
            rebuild();
        });
    }
    Q_EMIT sourceModelChanged();
    rebuild();
}

bool AgendaModel::hideEmptyDays() const
{
    return m_hideEmptyDays;
}

void AgendaModel::setHideEmptyDays(bool hide)
{
    if (m_hideEmptyDays == hide) {
        return;
    }
    m_hideEmptyDays = hide;
    Q_EMIT hideEmptyDaysChanged();
    rebuild();
}

bool AgendaModel::showTodos() const
{
    return m_showTodos;
}

void AgendaModel::setShowTodos(bool show)
{
    if (m_showTodos == show) {
        return;
    }
    m_showTodos = show;
    Q_EMIT showTodosChanged();
    rebuild();
}

bool AgendaModel::showSubTodos() const
{
    return m_showSubTodos;
}

void AgendaModel::setShowSubTodos(bool show)
{
    if (m_showSubTodos == show) {
        return;
    }
    m_showSubTodos = show;
    Q_EMIT showSubTodosChanged();
    rebuild();
}

int AgendaModel::indexForDate(const Merkuro::KDateTime &date) const
{
    const auto it = std::lower_bound(m_rows.cbegin(), m_rows.cend(), date.date(), [](const Row &row, const QDate &date) {
        return row.date < date;
    });
    return it == m_rows.cend() ? m_rows.size() - 1 : std::distance(m_rows.cbegin(), it);
}

int AgendaModel::indexForKey(const QString &key) const
{
    const auto it = std::find_if(m_rows.cbegin(), m_rows.cend(), [&key](const Row &row) {
        return row.key == key;
    });
    return it == m_rows.cend() ? -1 : std::distance(m_rows.cbegin(), it);
}

Merkuro::KDateTime AgendaModel::dateAt(int row) const
{
    return row >= 0 && row < m_rows.size() ? Merkuro::KDateTime(m_rows.at(row).date.startOfDay()) : Merkuro::KDateTime();
}

QString AgendaModel::keyAt(int row) const
{
    return row >= 0 && row < m_rows.size() ? m_rows.at(row).key : QString();
}

bool AgendaModel::loadAround(const Merkuro::KDateTime &date)
{
    if (!m_source || !date.date().isValid()) {
        return false;
    }
    const auto first = QDate(date.year(), date.month(), 1).addMonths(-1);
    const auto end = first.addMonths(3);
    if (date.date() >= m_source->start().date() && date.date() < m_source->start().date().addDays(m_source->length())) {
        return false;
    }
    m_source->setStart(Merkuro::KDateTime(first.startOfDay()));
    m_source->setLength(first.daysTo(end));
    rebuild();
    return true;
}

void AgendaModel::extendRange(bool forward)
{
    if (!m_source || !m_source->start().date().isValid()) {
        return;
    }
    const auto first = m_source->start().date();
    const auto end = first.addDays(m_source->length());
    auto newFirst = forward ? first : first.addMonths(-1);
    auto newEnd = forward ? end.addMonths(1) : end;
    // Bound recurrence expansion and memory use even after long scrolling sessions.
    if (newFirst.addMonths(12) < newEnd) {
        if (forward) {
            newFirst = newEnd.addMonths(-12);
        } else {
            newEnd = newFirst.addMonths(12);
        }
    }
    const Merkuro::KDateTime start(newFirst.startOfDay());
    const int length = newFirst.daysTo(newEnd);
    // The source drops rows after each step. This order keeps the days both ranges share.
    if (forward) {
        m_source->setStart(start);
        m_source->setLength(length);
    } else {
        m_source->setLength(length);
        m_source->setStart(start);
    }
    rebuild();
}

void AgendaModel::rebuild()
{
    // A single refresh can insert, remove and update several occurrence rows.
    m_rebuildPending = m_source && m_source->loading();
    if (m_rebuildPending) {
        return;
    }
    QMap<QDate, QList<Row>> days;
    if (m_source) {
        const auto first = m_source->start().date();
        const auto end = first.addDays(m_source->length());
        static constexpr auto roles = std::to_array<std::pair<int, QStringView>>({
            {IncidenceOccurrenceModel::Summary, u"text"},
            {IncidenceOccurrenceModel::Description, u"description"},
            {IncidenceOccurrenceModel::Location, u"location"},
            {IncidenceOccurrenceModel::StartTime, u"startTime"},
            {IncidenceOccurrenceModel::EndTime, u"endTime"},
            {IncidenceOccurrenceModel::AllDay, u"allDay"},
            {IncidenceOccurrenceModel::TodoCompleted, u"todoCompleted"},
            {IncidenceOccurrenceModel::Priority, u"priority"},
            {IncidenceOccurrenceModel::DurationString, u"durationString"},
            {IncidenceOccurrenceModel::Recurs, u"recurs"},
            {IncidenceOccurrenceModel::HasReminders, u"hasReminders"},
            {IncidenceOccurrenceModel::IsOverdue, u"isOverdue"},
            {IncidenceOccurrenceModel::IsReadOnly, u"isReadOnly"},
            {IncidenceOccurrenceModel::Color, u"color"},
            {IncidenceOccurrenceModel::CollectionId, u"collectionId"},
            {IncidenceOccurrenceModel::IncidenceId, u"incidenceId"},
            {IncidenceOccurrenceModel::IncidenceType, u"incidenceType"},
            {IncidenceOccurrenceModel::IncidenceTypeStr, u"incidenceTypeStr"},
            {IncidenceOccurrenceModel::IncidenceTypeIcon, u"incidenceTypeIcon"},
            {IncidenceOccurrenceModel::IncidencePtr, u"incidencePtr"},
            {IncidenceOccurrenceModel::IncidenceOccurrence, u"incidenceOccurrence"},
            {IncidenceOccurrenceModel::Resizeable, u"resizeable"},
            {IncidenceOccurrenceModel::CalendarColors, u"calendarColors"},
            {IncidenceOccurrenceModel::CollectionIds, u"collectionIds"},
        });
        for (int i = 0; i < m_source->rowCount(); ++i) {
            const auto idx = m_source->index(i, 0);
            const auto ptr = idx.data(IncidenceOccurrenceModel::IncidencePtr).value<KCalendarCore::Incidence::Ptr>();
            if (ptr && ptr->type() == KCalendarCore::Incidence::TypeTodo && (!m_showTodos || (!m_showSubTodos && !ptr->relatedTo().isEmpty()))) {
                continue;
            }
            QVariantMap incidence;
            for (const auto &[role, name] : roles) {
                incidence.insert(name.toString(), idx.data(role));
            }
            const auto startTime = idx.data(IncidenceOccurrenceModel::StartTime).value<Merkuro::KDateTime>().dateTime();
            const auto endTime = idx.data(IncidenceOccurrenceModel::EndTime).value<Merkuro::KDateTime>().dateTime();
            if (!startTime.isValid()) {
                continue;
            }
            auto lastDay = endTime.isValid() ? endTime.date() : startTime.date();
            // KCalendarCore's all-day end dates are inclusive. Timed midnight ends are exclusive.
            if (!idx.data(IncidenceOccurrenceModel::AllDay).toBool() && endTime > startTime && endTime.time() == QTime(0, 0)) {
                lastDay = lastDay.addDays(-1);
            }
            lastDay = std::max(lastDay, startTime.date());
            incidence.insert(u"dayCount"_s, startTime.date().daysTo(lastDay) + 1);
            const auto occurrenceKey = QString::fromUtf8(QJsonDocument(QJsonArray{
                                                                           idx.data(IncidenceOccurrenceModel::CollectionId).toString(),
                                                                           idx.data(IncidenceOccurrenceModel::IncidenceId).toString(),
                                                                           startTime.toString(Qt::ISODateWithMs),
                                                                       })
                                                             .toJson(QJsonDocument::Compact));
            for (auto day = std::max(first, startTime.date()); day <= lastDay && day < end; day = day.addDays(1)) {
                auto payload = incidence;
                payload.insert(u"dayNumber"_s, startTime.date().daysTo(day) + 1);
                days[day].append({day, day.toString(Qt::ISODate) + occurrenceKey, payload});
            }
        }
        const auto today = QDate::currentDate();
        if (today >= first && today < end && !days.contains(today)) {
            days[today].append({today, today.toString(Qt::ISODate), {}});
        }
        if (!m_hideEmptyDays) {
            for (auto day = first; day.isValid() && day < end; day = day.addDays(1)) {
                if (!days.contains(day)) {
                    days[day].append({day, day.toString(Qt::ISODate), {}});
                }
            }
        }
    }

    QList<Row> rows;
    for (auto &day : days) {
        std::sort(day.begin(), day.end(), [](const Row &a, const Row &b) {
            const bool aAllDay = a.incidence.value(u"allDay"_s).toBool();
            const bool bAllDay = b.incidence.value(u"allDay"_s).toBool();
            if (aAllDay != bAllDay) {
                return aAllDay;
            }
            const auto aStart = a.incidence.value(u"startTime"_s).value<Merkuro::KDateTime>().dateTime();
            const auto bStart = b.incidence.value(u"startTime"_s).value<Merkuro::KDateTime>().dateTime();
            return aStart == bStart ? a.key < b.key : aStart < bStart;
        });
        rows.append(day);
    }

    Q_EMIT aboutToRebuild();
    QSet<QString> newKeys;
    for (const auto &row : rows) {
        newKeys.insert(row.key);
    }
    // Remove only vanished rows, preserving persistent indexes for surviving occurrences.
    for (qsizetype last = m_rows.size() - 1; last >= 0;) {
        if (newKeys.contains(m_rows.at(last).key)) {
            --last;
            continue;
        }
        auto first = last;
        while (first > 0 && !newKeys.contains(m_rows.at(first - 1).key)) {
            --first;
        }
        beginRemoveRows({}, first, last);
        m_rows.remove(first, last - first + 1);
        endRemoveRows();
        last = first - 1;
    }
    QSet<QString> oldKeys;
    for (const auto &row : m_rows) {
        oldKeys.insert(row.key);
    }
    for (qsizetype i = 0; i < rows.size();) {
        if (i < m_rows.size() && m_rows.at(i).key == rows.at(i).key) {
            ++i;
        } else if (oldKeys.contains(rows.at(i).key)) {
            const auto it = std::find_if(m_rows.cbegin() + i, m_rows.cend(), [&rows, i](const Row &row) {
                return row.key == rows.at(i).key;
            });
            const auto from = std::distance(m_rows.cbegin(), it);
            beginMoveRows({}, from, from, {}, i);
            m_rows.move(from, i);
            endMoveRows();
            ++i;
        } else {
            auto end = i + 1;
            while (end < rows.size() && !oldKeys.contains(rows.at(end).key)) {
                ++end;
            }
            beginInsertRows({}, i, end - 1);
            for (auto j = i; j < end; ++j) {
                m_rows.insert(j, rows.at(j));
            }
            endInsertRows();
            i = end;
        }
    }
    for (qsizetype i = 0; i < rows.size(); ++i) {
        if (m_rows.at(i).incidence != rows.at(i).incidence) {
            m_rows[i] = rows.at(i);
            Q_EMIT dataChanged(index(i, 0), index(i, 0), {IncidenceDataRole});
        }
    }
    Q_EMIT rebuilt();
}

#include "moc_agendamodel.cpp"
