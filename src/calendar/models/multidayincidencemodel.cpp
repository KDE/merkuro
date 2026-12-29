// Copyright (c) 2018 Michael Bohlender <michael.bohlender@kdemail.net>
// Copyright (c) 2018 Christian Mollekopf <mollekopf@kolabsys.com>
// Copyright (c) 2018 Rémi Nicole <minijackson@riseup.net>
// Copyright (c) 2021 Carl Schwan <carlschwan@kde.org>
// SPDX-FileCopyrightText: 2021 Claudio Cambra <claudio.cambra@gmail.com>
// SPDX-License-Identifier: LGPL-2.0-or-later

#include "multidayincidencemodel.h"
#include "hourlyincidencemodel.h"
#include <QBitArray>
using namespace Qt::Literals::StringLiterals;
using namespace std::chrono_literals;

MultiDayIncidenceModel::MultiDayIncidenceModel(QObject *parent)
    : QAbstractListModel(parent)
{
    m_refreshTimer.setSingleShot(true);
    m_refreshTimer.setInterval(m_active ? 200ms : 1000ms);
    m_refreshTimer.callOnTimeout(this, [this]() {
        Q_EMIT dataChanged(index(0, 0), index(rowCount() - 1, 0));
    });
}

void MultiDayIncidenceModel::classBegin()
{
}

void MultiDayIncidenceModel::componentComplete()
{
    beginResetModel();
    m_initialized = true;
    endResetModel();
}

void MultiDayIncidenceModel::scheduleReset()
{
    if (!m_refreshTimer.isActive()) {
        m_refreshTimer.start();
    }
}

int MultiDayIncidenceModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid() || !mSourceModel || !m_initialized) {
        return 0;
    }

    // Number of weeks
    return qMax(mSourceModel->length() / mPeriodLength, 1);
}

static long long getDuration(const QDate &start, const QDate &end)
{
    return qMax(start.daysTo(end) + 1, 1ll);
}

// The end of a timed event is exclusive: one that ends at midnight does not touch the next day.
// All-day ends are inclusive, and a to-do is still due on the day of its due time.
static QDate lastDate(const QModelIndex &idx)
{
    const auto start = idx.data(IncidenceOccurrenceModel::StartTime).value<Merkuro::KDateTime>().dateTime();
    const auto end = idx.data(IncidenceOccurrenceModel::EndTime).value<Merkuro::KDateTime>().dateTime();
    const auto isEvent = idx.data(IncidenceOccurrenceModel::IncidenceType).value<KCalendarCore::IncidenceBase::IncidenceType>() == Incidence::TypeEvent;
    if (isEvent && end > start && !idx.data(IncidenceOccurrenceModel::AllDay).toBool()) {
        return end.addMSecs(-1).date();
    }
    return end.date();
}

static bool isInPeriod(const QModelIndex &idx, const QDate &periodStart, int periodLength)
{
    const auto start = idx.data(IncidenceOccurrenceModel::StartTime).value<Merkuro::KDateTime>().date();
    return lastDate(idx) >= periodStart && start < periodStart.addDays(periodLength);
}

// We first sort all occurrences so we get all-day first (sorted by duration),
// and then the rest sorted by start-date.
QList<QModelIndex> MultiDayIncidenceModel::sortedIncidencesFromSourceModel(const QDate &rowStart) const
{
    QList<QModelIndex> sorted;
    sorted.reserve(mSourceModel->rowCount());
    // Get incidences from source model
    for (int row = 0; row < mSourceModel->rowCount(); row++) {
        const auto srcIdx = mSourceModel->index(row, 0, {});

        // Skip incidences not part of the week
        if (!isInPeriod(srcIdx, rowStart, mPeriodLength)) {
            // qCWarning(MERKURO_CALENDAR_LOG) << "Skipping because not part of this week";
            continue;
        }

        if (!incidencePassesFilter(srcIdx)) {
            continue;
        }

        // qCWarning(MERKURO_CALENDAR_LOG) << "found " << srcIdx.data(IncidenceOccurrenceModel::StartTime).toDateTime() <<
        // srcIdx.data(IncidenceOccurrenceModel::Summary).toString();
        sorted.append(srcIdx);
    }

    // Sort incidences by date
    std::sort(sorted.begin(), sorted.end(), [&](const QModelIndex &left, const QModelIndex &right) {
        // All-day first, sorted by duration (in the hope that we can fit multiple on the same line)
        const auto leftAllDay = left.data(IncidenceOccurrenceModel::AllDay).toBool();
        const auto rightAllDay = right.data(IncidenceOccurrenceModel::AllDay).toBool();

        const auto leftDuration = getDuration(left.data(IncidenceOccurrenceModel::StartTime).value<Merkuro::KDateTime>().date(), lastDate(left));
        const auto rightDuration = getDuration(right.data(IncidenceOccurrenceModel::StartTime).value<Merkuro::KDateTime>().date(), lastDate(right));

        const auto leftDt = left.data(IncidenceOccurrenceModel::StartTime).value<Merkuro::KDateTime>().dateTime();
        const auto rightDt = right.data(IncidenceOccurrenceModel::StartTime).value<Merkuro::KDateTime>().dateTime();

        if (leftAllDay && !rightAllDay) {
            return true;
        }
        if (!leftAllDay && rightAllDay) {
            return false;
        }
        if (leftAllDay && rightAllDay) {
            return leftDuration < rightDuration;
        }

        // The rest sorted by start date
        if (leftDt != rightDt) {
            return leftDt < rightDt;
        }
        return leftDuration < rightDuration;
    });

    return sorted;
}

/*
 * Layout the lines:
 *
 * The line grouping algorithm then always picks the first incidence,
 * and tries to add more to the same line.
 *
 * We never mix all-day and non-all day, and otherwise try to fit as much as possible
 * on the same line. Same day time-order should be preserved because of the sorting.
 */
QVariantList MultiDayIncidenceModel::layoutLines(const QDate &rowStart) const
{
    auto getStart = [&rowStart](const QDate &start) {
        return qMax(rowStart.daysTo(start), 0ll);
    };

    QList<QModelIndex> sorted = sortedIncidencesFromSourceModel(rowStart);

    // for (const auto &srcIdx : sorted) {
    //     qCWarning(MERKURO_CALENDAR_LOG) << "sorted " << srcIdx.data(IncidenceOccurrenceModel::StartTime).toDateTime() <<
    //     srcIdx.data(IncidenceOccurrenceModel::Summary).toString()
    //     << srcIdx.data(IncidenceOccurrenceModel::AllDay).toBool();
    // }

    QVariantList result;
    while (!sorted.isEmpty()) {
        const auto srcIdx = sorted.takeFirst();
        const auto startDate = srcIdx.data(IncidenceOccurrenceModel::StartTime).value<Merkuro::KDateTime>().date() < rowStart
            ? rowStart
            : srcIdx.data(IncidenceOccurrenceModel::StartTime).value<Merkuro::KDateTime>().date();
        const auto start = getStart(srcIdx.data(IncidenceOccurrenceModel::StartTime).value<Merkuro::KDateTime>().date());
        const auto duration = qMin(getDuration(startDate, lastDate(srcIdx)), mPeriodLength - start);

        // qCWarning(MERKURO_CALENDAR_LOG) << "First of line " << srcIdx.data(IncidenceOccurrenceModel::StartTime).toDateTime() << duration <<
        // srcIdx.data(IncidenceOccurrenceModel::Summary).toString();
        QList<IncidenceData> currentLine;

        auto addToLine = [&currentLine](const QModelIndex &idx, int start, int duration) {
            IncidenceData incidenceData;
            incidenceData.text = idx.data(IncidenceOccurrenceModel::Summary).toString();
            incidenceData.description = idx.data(IncidenceOccurrenceModel::Description).toString();
            incidenceData.location = idx.data(IncidenceOccurrenceModel::Location).toString();
            incidenceData.startTime = idx.data(IncidenceOccurrenceModel::StartTime).value<Merkuro::KDateTime>();
            incidenceData.endTime = idx.data(IncidenceOccurrenceModel::EndTime).value<Merkuro::KDateTime>();
            incidenceData.allDay = idx.data(IncidenceOccurrenceModel::AllDay).toBool();
            incidenceData.todoCompleted = idx.data(IncidenceOccurrenceModel::TodoCompleted).toBool();
            incidenceData.priority = idx.data(IncidenceOccurrenceModel::Priority).toInt();
            incidenceData.starts = start;
            incidenceData.duration = duration;
            incidenceData.durationString = idx.data(IncidenceOccurrenceModel::DurationString).toString();
            incidenceData.recurs = idx.data(IncidenceOccurrenceModel::Recurs).toBool();
            incidenceData.hasReminders = idx.data(IncidenceOccurrenceModel::HasReminders).toBool();
            incidenceData.isOverdue = idx.data(IncidenceOccurrenceModel::IsOverdue).toBool();
            incidenceData.isReadOnly = idx.data(IncidenceOccurrenceModel::IsReadOnly).toBool();
            incidenceData.color = idx.data(IncidenceOccurrenceModel::Color).value<QColor>();
            incidenceData.collectionId = idx.data(IncidenceOccurrenceModel::CollectionId).value<Akonadi::Collection::Id>();
            incidenceData.incidenceId = idx.data(IncidenceOccurrenceModel::IncidenceId).toString();
            incidenceData.incidenceType = idx.data(IncidenceOccurrenceModel::IncidenceType).value<KCalendarCore::IncidenceBase::IncidenceType>();
            incidenceData.incidenceTypeStr = idx.data(IncidenceOccurrenceModel::IncidenceTypeStr).toString();
            incidenceData.incidenceTypeIcon = idx.data(IncidenceOccurrenceModel::IncidenceTypeIcon).toString();
            incidenceData.incidencePtr = idx.data(IncidenceOccurrenceModel::IncidencePtr).value<KCalendarCore::Incidence::Ptr>();
            incidenceData.incidenceOccurrence = idx.data(IncidenceOccurrenceModel::IncidenceOccurrence);
            incidenceData.calendarColors = idx.data(IncidenceOccurrenceModel::CalendarColors).value<QList<QColor>>();
            incidenceData.collectionIds = idx.data(IncidenceOccurrenceModel::CollectionIds).value<QList<qint64>>();
            currentLine.append(incidenceData);
        };

        // Add first incidence of line
        addToLine(srcIdx, start, duration);
        // const bool allDayLine = srcIdx.data(IncidenceOccurrenceModel::AllDay).toBool();

        // Fill line with incidences that fit
        QBitArray takenSpaces(mPeriodLength);
        // Set this incidence's space as taken
        for (int i = start; i < start + duration; i++) {
            takenSpaces[i] = true;
        }

        auto doesIntersect = [&](int start, int end) {
            for (int i = start; i < end; i++) {
                if (takenSpaces[i]) {
                    // qCWarning(MERKURO_CALENDAR_LOG) << "Found intersection " << start << end;
                    return true;
                }
            }

            // If incidence fits on line, set its space as taken
            for (int i = start; i < end; i++) {
                takenSpaces[i] = true;
            }
            return false;
        };

        for (auto it = sorted.begin(); it != sorted.end();) {
            const auto idx = *it;
            const auto startDate = idx.data(IncidenceOccurrenceModel::StartTime).value<Merkuro::KDateTime>().date() < rowStart
                ? rowStart
                : idx.data(IncidenceOccurrenceModel::StartTime).value<Merkuro::KDateTime>().date();
            const auto start = getStart(idx.data(IncidenceOccurrenceModel::StartTime).value<Merkuro::KDateTime>().date());
            const auto duration = qMin(getDuration(startDate, lastDate(idx)), mPeriodLength - start);
            const auto end = start + duration;

            // This leaves a space in rows with all day events, making this y area of the row exclusively for all day events
            /*if (allDayLine && !idx.data(IncidenceOccurrenceModel::AllDay).toBool()) {
                continue;
            }*/

            if (doesIntersect(start, end)) {
                it++;
            } else {
                addToLine(idx, start, duration);
                it = sorted.erase(it);
            }
        }
        // qCWarning(MERKURO_CALENDAR_LOG) << "Appending line " << currentLine;
        result.append(QVariant::fromValue(currentLine));
    }
    return result;
}

QVariant MultiDayIncidenceModel::data(const QModelIndex &index, int role) const
{
    Q_ASSERT(hasIndex(index.row(), index.column()) && mSourceModel);

    const auto rowStart = mSourceModel->start().date().addDays(index.row() * mPeriodLength);

    switch (role) {
    case PeriodStartDateRole:
        return QVariant::fromValue(Merkuro::KDateTime(rowStart.startOfDay()));
    case IncidencesRole:
        return layoutLines(rowStart);
    default:
        return {};
    }
}

IncidenceOccurrenceModel *MultiDayIncidenceModel::model() const
{
    return mSourceModel;
}

void MultiDayIncidenceModel::setModel(IncidenceOccurrenceModel *model)
{
    beginResetModel();
    mSourceModel = model;
    Q_EMIT modelChanged();
    endResetModel();

    auto resetModel = [this] {
        if (!m_refreshTimer.isActive()) {
            m_refreshTimer.start();
        }
    };

    connect(model, &QAbstractItemModel::dataChanged, this, &MultiDayIncidenceModel::slotSourceDataChanged);
    connect(model, &QAbstractItemModel::layoutChanged, this, resetModel);
    connect(model, &QAbstractItemModel::modelReset, this, resetModel);
    connect(model, &QAbstractItemModel::rowsMoved, this, resetModel);
    connect(model, &QAbstractItemModel::rowsInserted, this, resetModel);
    connect(model, &QAbstractItemModel::rowsRemoved, this, resetModel);
    connect(model, &IncidenceOccurrenceModel::lengthChanged, this, [this] {
        beginResetModel();
        endResetModel();
    });
    connect(model, &IncidenceOccurrenceModel::startChanged, this, [this] {
        m_refreshTimer.stop();
        Q_EMIT dataChanged(index(0, 0), index(rowCount() - 1, 0));
    });
}

void MultiDayIncidenceModel::slotSourceDataChanged(const QModelIndex &upperLeft, const QModelIndex &bottomRight)
{
    if (m_refreshTimer.isActive()) {
        // We don't care resetting will be done soon
        return;
    }

    QSet<int> rows;

    for (int i = upperLeft.row(); i <= bottomRight.row(); ++i) {
        const auto sourceModelIndex = mSourceModel->index(i, 0, {});
        const auto sourceModelStartDate = mSourceModel->start().date();
        const auto start = sourceModelIndex.data(IncidenceOccurrenceModel::StartTime).value<Merkuro::KDateTime>().date();
        const int first = qMax(0, int(sourceModelStartDate.daysTo(start) / mPeriodLength));
        const int last = qMin(rowCount() - 1, int(sourceModelStartDate.daysTo(lastDate(sourceModelIndex)) / mPeriodLength));
        for (int row = first; row <= last; ++row) {
            rows.insert(row);
        }
    }

    for (const auto row : std::as_const(rows)) {
        Q_EMIT dataChanged(index(row, 0), index(row, 0), {IncidencesRole});
    }
}

int MultiDayIncidenceModel::periodLength() const
{
    return mPeriodLength;
}

void MultiDayIncidenceModel::setPeriodLength(int periodLength)
{
    if (mPeriodLength == periodLength) {
        return;
    }
    beginResetModel();
    mPeriodLength = periodLength;
    Q_EMIT periodLengthChanged();
    endResetModel();
}

MultiDayIncidenceModel::Filters MultiDayIncidenceModel::filters() const
{
    return m_filters;
}

void MultiDayIncidenceModel::setFilters(MultiDayIncidenceModel::Filters filters)
{
    if (m_filters == filters) {
        return;
    }
    m_filters = filters;
    Q_EMIT filtersChanged();

    scheduleReset();
}

bool MultiDayIncidenceModel::showTodos() const
{
    return m_showTodos;
}

void MultiDayIncidenceModel::setShowTodos(const bool showTodos)
{
    if (showTodos == m_showTodos) {
        return;
    }

    m_showTodos = showTodos;
    Q_EMIT showTodosChanged();

    scheduleReset();
}

bool MultiDayIncidenceModel::showSubTodos() const
{
    return m_showSubTodos;
}

void MultiDayIncidenceModel::setShowSubTodos(const bool showSubTodos)
{
    if (showSubTodos == m_showSubTodos) {
        return;
    }

    m_showSubTodos = showSubTodos;
    Q_EMIT showSubTodosChanged();

    scheduleReset();
}

bool MultiDayIncidenceModel::incidencePassesFilter(const QModelIndex &idx) const
{
    if (!m_filters && m_showTodos && m_showSubTodos) {
        return true;
    }

    bool include = true;

    if (m_filters) {
        // Start out assuming the worst, filter everything out
        include = false;

        const auto start = idx.data(IncidenceOccurrenceModel::StartTime).value<Merkuro::KDateTime>().date();

        if (m_filters.testFlag(AllDayOnly) && idx.data(IncidenceOccurrenceModel::AllDay).toBool()) {
            include = true;
        }

        if (m_filters.testFlag(NoStartDateOnly) && !start.isValid()) {
            include = true;
        }

        if (m_filters.testFlag(MultiDayOnly) && idx.data(IncidenceOccurrenceModel::Duration).value<KCalendarCore::Duration>().asDays() >= 1) {
            include = true;
        }
    }

    const auto incidencePtr = idx.data(IncidenceOccurrenceModel::IncidencePtr).value<KCalendarCore::Incidence::Ptr>();
    const auto incidenceIsTodo = incidencePtr->type() == Incidence::TypeTodo;
    if (!m_showTodos && incidenceIsTodo) {
        include = false;
    } else if (m_showTodos && incidenceIsTodo && !m_showSubTodos && !incidencePtr->relatedTo().isEmpty()) {
        include = false;
    }

    return include;
}

int MultiDayIncidenceModel::incidenceCount() const
{
    int count = 0;

    for (int i = 0; i < rowCount(); i++) {
        const auto rowStart = mSourceModel->start().date().addDays(i * mPeriodLength);

        for (int row = 0; row < mSourceModel->rowCount(); row++) {
            const auto srcIdx = mSourceModel->index(row, 0, {});

            // Skip incidences not part of the week
            if (!isInPeriod(srcIdx, rowStart, mPeriodLength)) {
                // qCWarning(MERKURO_CALENDAR_LOG) << "Skipping because not part of this week";
                continue;
            }

            if (!incidencePassesFilter(srcIdx)) {
                continue;
            }

            count++;
        }
    }

    return count;
}

QList<int> MultiDayIncidenceModel::hiddenIncidencesPerDay(const QVariantList &lines, int shownLines) const
{
    QList<int> counts(mPeriodLength, 0);
    for (const auto &line : lines.mid(shownLines)) {
        const auto incidences = line.value<QList<IncidenceData>>();
        for (const auto &incidence : incidences) {
            const int end = qMin(int(incidence.starts + incidence.duration), mPeriodLength);
            for (int day = incidence.starts; day < end; ++day) {
                ++counts[day];
            }
        }
    }
    return counts;
}

bool MultiDayIncidenceModel::active() const
{
    return m_active;
}

void MultiDayIncidenceModel::setActive(const bool active)
{
    if (active == m_active) {
        return;
    }

    m_active = active;
    Q_EMIT activeChanged();

    if (active && m_refreshTimer.isActive()) {
        m_refreshTimer.stop();
        Q_EMIT dataChanged(index(0, 0), index(rowCount() - 1, 0));
    }
    m_refreshTimer.setInterval(active ? 200ms : 1000ms);
}

QHash<int, QByteArray> MultiDayIncidenceModel::roleNames() const
{
    return {
        {IncidencesRole, "incidences"_ba},
        {PeriodStartDateRole, "periodStartDate"_ba},
    };
}

#include "moc_multidayincidencemodel.cpp"
