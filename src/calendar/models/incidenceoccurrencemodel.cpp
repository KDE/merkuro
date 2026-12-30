// Copyright (c) 2018 Michael Bohlender <michael.bohlender@kdemail.net>
// Copyright (c) 2018 Christian Mollekopf <mollekopf@kolabsys.com>
// Copyright (c) 2018 Rémi Nicole <minijackson@riseup.net>
// Copyright (c) 2021 Carl Schwan <carlschwan@kde.org>
// Copyright (c) 2021 Claudio Cambra <claudio.cambra@gmail.com>
// SPDX-License-Identifier: LGPL-2.0-or-later

#include "incidenceoccurrencemodel.h"
#include "merkuro_calendar_debug.h"

#include "../filter.h"
#include "../utils.h"
#include <Akonadi/EntityTreeModel>
#include <KCalendarCore/OccurrenceIterator>
#include <KLocalizedString>
#include <KSharedConfig>

#include <QSet>

#include <algorithm>
#include <utility>
using namespace Qt::Literals::StringLiterals;
IncidenceOccurrenceModel::IncidenceOccurrenceModel(QObject *parent)
    : QAbstractListModel(parent)
    , m_coreCalendar(nullptr)
{
    m_resetThrottlingTimer.setSingleShot(true);
    QObject::connect(&m_resetThrottlingTimer, &QTimer::timeout, this, &IncidenceOccurrenceModel::resetFromSource);

    m_colorWatcher = KConfigWatcher::create(KSharedConfig::openConfig());

    connect(m_colorWatcher.data(), &KConfigWatcher::configChanged, this, [this](const KConfigGroup &group) {
        if (group.name() == QLatin1StringView("Resources Colors")) {
            scheduleReset();
        }
    });
}

void IncidenceOccurrenceModel::setStart(const Merkuro::KDateTime &start)
{
    if (start.date() == mStart) {
        return;
    }

    mStart = start.date();
    mEnd = mStart.addDays(mLength);
    dropOccurrencesOutsideRange();
    Q_EMIT startChanged();

    scheduleReset();
}

Merkuro::KDateTime IncidenceOccurrenceModel::start() const
{
    return Merkuro::KDateTime(mStart.startOfDay());
}

void IncidenceOccurrenceModel::setLength(int length)
{
    if (mLength == length) {
        return;
    }
    mLength = length;
    mEnd = mStart.addDays(mLength);
    dropOccurrencesOutsideRange();
    Q_EMIT lengthChanged();

    scheduleReset();
}

QDateTime IncidenceOccurrenceModel::rangeStart() const
{
    return QDateTime(mStart, {0, 0, 0});
}

QDateTime IncidenceOccurrenceModel::rangeEnd() const
{
    return QDateTime(mEnd, {12, 59, 59});
}

bool IncidenceOccurrenceModel::overlapsRange(const Occurrence &occurrence, const QDateTime &rangeStart, const QDateTime &rangeEnd)
{
    if (occurrence.start > rangeEnd) {
        return false;
    }
    if (occurrence.start >= rangeStart) {
        return true;
    }
    // KCalendarCore's all-day end dates are inclusive, timed ends are exclusive
    return occurrence.allDay ? occurrence.end >= rangeStart : occurrence.end > rangeStart;
}

void IncidenceOccurrenceModel::dropOccurrencesOutsideRange()
{
    // Occurrences outside the new range must not be shown until it is loaded; the others stay
    const auto outside = [start = rangeStart(), end = rangeEnd()](const Occurrence &occurrence) {
        return !overlapsRange(occurrence, start, end);
    };
    for (int last = m_incidences.size() - 1; last >= 0;) {
        if (!outside(m_incidences.at(last))) {
            --last;
            continue;
        }
        int first = last;
        while (first > 0 && outside(m_incidences.at(first - 1))) {
            --first;
        }
        beginRemoveRows({}, first, last);
        m_incidences.remove(first, last - first + 1);
        endRemoveRows();
        last = first - 1;
    }
}

int IncidenceOccurrenceModel::length() const
{
    return mLength;
}

Filter *IncidenceOccurrenceModel::filter() const
{
    return mFilter;
}

void IncidenceOccurrenceModel::setFilter(Filter *filter)
{
    if (mFilter == filter) {
        return;
    }
    if (mFilter) {
        disconnect(mFilter, nullptr, this, nullptr);
    }
    mFilter = filter;
    if (mFilter) {
        connect(mFilter, &Filter::collectionIdChanged, this, &IncidenceOccurrenceModel::scheduleReset);
        connect(mFilter, &Filter::nameChanged, this, &IncidenceOccurrenceModel::scheduleReset);
        connect(mFilter, &Filter::tagsChanged, this, &IncidenceOccurrenceModel::scheduleReset);
    }
    Q_EMIT filterChanged();

    scheduleReset();
}

bool IncidenceOccurrenceModel::loading() const
{
    return m_loading;
}

void IncidenceOccurrenceModel::setLoading(const bool loading)
{
    if (loading == m_loading) {
        return;
    }

    m_loading = loading;
    Q_EMIT loadingChanged();
}

int IncidenceOccurrenceModel::resetThrottleInterval() const
{
    return m_resetThrottleInterval;
}

void IncidenceOccurrenceModel::setResetThrottleInterval(const int resetThrottleInterval)
{
    if (resetThrottleInterval == m_resetThrottleInterval) {
        return;
    }

    m_resetThrottleInterval = resetThrottleInterval;
    Q_EMIT resetThrottleIntervalChanged();
}

void IncidenceOccurrenceModel::scheduleReset()
{
    if (!m_resetThrottlingTimer.isActive()) {
        // Instant update, but then only refresh every interval at most.
        m_resetThrottlingTimer.start(m_resetThrottleInterval);
    }
}

void IncidenceOccurrenceModel::resetFromSource()
{
    if (!m_coreCalendar) {
        qCWarning(MERKURO_CALENDAR_LOG) << "Not resetting IOC from source as no core calendar set.";
        return;
    }

    if (m_resetThrottlingTimer.isActive()) {
        return;
    }

    setLoading(true);

    QList<Occurrence> occurrences;
    struct CollectionInfo {
        QColor color;
        bool readOnly;
    };
    QHash<qint64, CollectionInfo> collections;

    KCalendarCore::OccurrenceIterator occurrenceIterator(*m_coreCalendar, rangeStart(), rangeEnd());

    while (occurrenceIterator.hasNext()) {
        occurrenceIterator.next();
        const auto incidence = occurrenceIterator.incidence();

        if (!incidencePassesFilter(incidence)) {
            continue;
        }

        const auto occurrenceStartEnd = incidenceOccurrenceStartEnd(occurrenceIterator.occurrenceStartDate(), incidence);
        const auto start = occurrenceStartEnd.first;
        const auto end = occurrenceStartEnd.second;

        const auto item = m_coreCalendar->item(incidence);
        const auto collectionId = item.isValid() && item.parentCollection().isValid() ? item.parentCollection().id() : qint64{};
        auto info = collections.constFind(collectionId);
        if (info == collections.cend()) {
            const auto collection = m_coreCalendar->collection(collectionId);
            info = collections.insert(collectionId, {CalendarUtils::collectionColor(collection), collection.rights().testFlag(Akonadi::Collection::ReadOnly)});
        }
        const Occurrence occurrence{
            .start = start,
            .end = end,
            .incidence = incidence,
            .color = incidence->color().isEmpty() ? info->color : QColor(incidence->color()),
            .collectionId = collectionId,
            .allDay = incidence->allDay(),
            .collectionIds = {collectionId},
            .calendarColor = info->color,
            .recurrenceId = occurrenceIterator.recurrenceId(),
            .readOnly = info->readOnly,
        };

        occurrences.append(occurrence);
    }

    updateOccurrences(mergeOccurrences(occurrences));
    setLoading(false);
}

void IncidenceOccurrenceModel::updateOccurrences(const QList<Occurrence> &occurrences)
{
    const auto changedUids = std::exchange(m_changedUids, {});
    const auto sameOccurrence = [](const Occurrence &a, const Occurrence &b) {
        return a.incidence->uid() == b.incidence->uid() && a.recurrenceId == b.recurrenceId && a.start == b.start && a.end == b.end && a.allDay == b.allDay;
    };

    // Keep the common prefix and suffix, including rows whose display data changed.
    const int oldCount = m_incidences.size();
    const int newCount = occurrences.size();
    int first = 0;
    while (first < oldCount && first < newCount && sameOccurrence(m_incidences.at(first), occurrences.at(first))) {
        ++first;
    }
    int oldEnd = oldCount;
    int newEnd = newCount;
    while (oldEnd > first && newEnd > first && sameOccurrence(m_incidences.at(oldEnd - 1), occurrences.at(newEnd - 1))) {
        --oldEnd;
        --newEnd;
    }
    if (first < oldEnd) {
        beginRemoveRows({}, first, oldEnd - 1);
        m_incidences.remove(first, oldEnd - first);
        endRemoveRows();
    }
    if (first < newEnd) {
        beginInsertRows({}, first, newEnd - 1);
        if (m_incidences.isEmpty()) {
            m_incidences = occurrences;
        } else {
            for (int row = first; row < newEnd; ++row) {
                m_incidences.insert(row, occurrences.at(row));
            }
        }
        endInsertRows();
    }

    // Akonadi can update an incidence in place, keeping the same shared pointer.
    int firstChanged = -1;
    for (int row = 0; row < newCount; ++row) {
        if (row >= first && row < newEnd) {
            continue;
        }
        const auto &occurrence = occurrences.at(row);
        if (m_incidences.at(row) != occurrence || changedUids.contains(occurrence.incidence->uid())) {
            m_incidences[row] = occurrence;
            if (firstChanged < 0) {
                firstChanged = row;
            }
        } else if (firstChanged >= 0) {
            Q_EMIT dataChanged(index(firstChanged, 0), index(row - 1, 0));
            firstChanged = -1;
        }
    }
    if (firstChanged >= 0) {
        Q_EMIT dataChanged(index(firstChanged, 0), index(newCount - 1, 0));
    }
}

// Copies of a meeting often list different attendees, or none, so only two lists
// without anyone in common tell events apart.
static bool haveOnlyDifferentPeople(const KCalendarCore::Incidence::Ptr &a, const KCalendarCore::Incidence::Ptr &b)
{
    const auto people = [](const KCalendarCore::Incidence::Ptr &incidence) {
        QSet<QString> emails;
        const auto attendees = incidence->attendees();
        for (const auto &attendee : attendees) {
            emails.insert(attendee.email().toLower());
        }
        emails.remove(QString());
        // Some servers list the organizer as an attendee, others don't
        if (!emails.isEmpty()) {
            emails.insert(incidence->organizer().email().toLower());
            emails.remove(QString());
        }
        return emails;
    };
    const auto peopleA = people(a);
    const auto peopleB = people(b);
    return !peopleA.isEmpty() && !peopleB.isEmpty() && !peopleA.intersects(peopleB);
}

// Copies of an event share its scheduling ID (the iTIP UID); their internal UIDs differ.
// Events added to each calendar separately don't, so the same title and times count too.
// Only events from different calendars are merged. The main copy is a writable one if
// there is one, and the row stays where its earliest copy was.
QList<IncidenceOccurrenceModel::Occurrence> IncidenceOccurrenceModel::mergeOccurrences(const QList<Occurrence> &occurrences)
{
    // All-day events compare by date, whatever their time zone
    const auto point = [](const Occurrence &occurrence, const QDateTime &dateTime) {
        if (!dateTime.isValid()) {
            return QString();
        }
        return occurrence.allDay ? dateTime.date().toString(Qt::ISODate) : QString::number(dateTime.toMSecsSinceEpoch());
    };
    const auto keyFor = [&point](const Occurrence &occurrence) {
        return QStringList{occurrence.incidence->schedulingID(), point(occurrence, occurrence.recurrenceId), point(occurrence, occurrence.start)}.join(
            QChar(0x1f));
    };
    const auto contentKeyFor = [&point](const Occurrence &occurrence, const QString &title) {
        return QStringList{title, point(occurrence, occurrence.start), point(occurrence, occurrence.end)}.join(QChar(0x1f));
    };

    QList<QList<qsizetype>> groups; // indices into occurrences
    QHash<QString, QList<qsizetype>> groupsByKey; // key -> indices into groups

    for (qsizetype i = 0; i < occurrences.size(); ++i) {
        const auto &occurrence = occurrences.at(i);
        if (occurrence.incidence->type() != KCalendarCore::IncidenceBase::TypeEvent) {
            groups.append(QList<qsizetype>{i});
            continue;
        }

        auto &candidateGroups = groupsByKey[keyFor(occurrence)];
        const auto target = std::find_if(candidateGroups.cbegin(), candidateGroups.cend(), [&](qsizetype groupIndex) {
            const auto &members = groups.at(groupIndex);
            return std::none_of(members.cbegin(), members.cend(), [&](qsizetype member) {
                return occurrences.at(member).collectionId == occurrence.collectionId;
            });
        });
        if (target == candidateGroups.cend()) {
            candidateGroups.append(groups.size());
            groups.append(QList<qsizetype>{i});
        } else {
            groups[*target].append(i);
        }
    }

    const auto mainCopyFirst = [&occurrences](qsizetype a, qsizetype b) {
        const auto &occurrenceA = occurrences.at(a);
        const auto &occurrenceB = occurrences.at(b);
        const bool readOnlyA = occurrenceA.incidence->isReadOnly();
        const bool readOnlyB = occurrenceB.incidence->isReadOnly();
        if (readOnlyA != readOnlyB) {
            return !readOnlyA;
        }
        return occurrenceA.collectionId < occurrenceB.collectionId;
    };

    // Only now, so that a copy with the same scheduling ID is preferred over a lookalike
    QList<QList<qsizetype>> contentGroups;
    QHash<QString, QList<qsizetype>> contentGroupsByKey; // key -> indices into contentGroups
    for (const auto &group : std::as_const(groups)) {
        // Copies can have different titles, compare the one that is shown
        const auto &occurrence = occurrences.at(*std::min_element(group.cbegin(), group.cend(), mainCopyFirst));
        const auto title = occurrence.incidence->summary().simplified().toCaseFolded();
        if (occurrence.incidence->type() != KCalendarCore::IncidenceBase::TypeEvent || title.isEmpty()) {
            contentGroups.append(group);
            continue;
        }

        // The same scheduling ID here means another occurrence of the same series
        const auto conflicts = [&occurrences](qsizetype a, qsizetype b) {
            return occurrences.at(a).collectionId == occurrences.at(b).collectionId
                || occurrences.at(a).incidence->schedulingID() == occurrences.at(b).incidence->schedulingID()
                || haveOnlyDifferentPeople(occurrences.at(a).incidence, occurrences.at(b).incidence);
        };
        auto &candidateGroups = contentGroupsByKey[contentKeyFor(occurrence, title)];
        const auto target = std::find_if(candidateGroups.cbegin(), candidateGroups.cend(), [&](qsizetype groupIndex) {
            const auto &members = contentGroups.at(groupIndex);
            return std::none_of(members.cbegin(), members.cend(), [&](qsizetype member) {
                return std::any_of(group.cbegin(), group.cend(), [&](qsizetype other) {
                    return conflicts(member, other);
                });
            });
        });
        if (target == candidateGroups.cend()) {
            candidateGroups.append(contentGroups.size());
            contentGroups.append(group);
        } else {
            contentGroups[*target].append(group);
        }
    }

    if (contentGroups.size() == occurrences.size()) {
        return occurrences; // Nothing to merge
    }

    QList<Occurrence> merged;
    merged.reserve(contentGroups.size());
    for (auto members : std::as_const(contentGroups)) {
        if (members.size() == 1) {
            merged.append(occurrences.at(members.first()));
            continue;
        }

        std::stable_sort(members.begin(), members.end(), mainCopyFirst);

        auto primary = occurrences.at(members.first());
        primary.collectionIds.clear();
        for (const auto member : std::as_const(members)) {
            const auto &copy = occurrences.at(member);
            primary.collectionIds.append(copy.collectionId);
            const auto color = copy.calendarColor.isValid() ? copy.calendarColor : copy.color;
            primary.calendarColors.append(color.isValid() ? color : QColor(Qt::gray));
        }
        merged.append(primary);
    }

    return merged;
}

int IncidenceOccurrenceModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) {
        return 0;
    }
    return m_incidences.size();
}

QVariant IncidenceOccurrenceModel::data(const QModelIndex &idx, int role) const
{
    Q_ASSERT(hasIndex(idx.row(), idx.column()));

    const auto &occurrence = m_incidences.at(idx.row());
    const auto incidence = occurrence.incidence;

    switch (role) {
    case Qt::DisplayRole:
    case Qt::EditRole:
    case Summary:
        return incidence->summary();
    case Qt::DecorationRole:
        switch (incidence->type()) {
        case KCalendarCore::IncidenceBase::TypeTodo:
            return QIcon::fromTheme(u"view-pim-tasks"_s);
        case KCalendarCore::IncidenceBase::TypeEvent:
            return QIcon::fromTheme(u"view-pim-calendar"_s);
        case KCalendarCore::IncidenceBase::TypeJournal:
            return QIcon::fromTheme(u"view-pim-journal"_s);
        default:
            Q_UNREACHABLE();
        }
    case Description:
        return incidence->description();
    case Location:
        return incidence->location();
    case StartTime:
        return QVariant::fromValue(Merkuro::KDateTime(occurrence.start));
    case EndTime:
        return QVariant::fromValue(Merkuro::KDateTime(occurrence.end));
    case Duration: {
        const KCalendarCore::Duration duration(occurrence.start, occurrence.end);
        return QVariant::fromValue(duration);
    }
    case DurationString: {
        const KCalendarCore::Duration duration(occurrence.start, occurrence.end);
        return CalendarUtils::formatSpelloutDuration(duration, m_format, occurrence.allDay);
    }
    case Recurs:
        return incidence->recurs();
    case HasReminders:
        return incidence->alarms().length() > 0;
    case Priority:
        return incidence->priority();
    case Color:
        return occurrence.color;
    case CollectionId:
        return occurrence.collectionId;
    case AllDay:
        return occurrence.allDay;
    case TodoCompleted: {
        if (incidence->type() != KCalendarCore::IncidenceBase::TypeTodo) {
            return false;
        }

        auto todo = incidence.staticCast<KCalendarCore::Todo>();
        return todo->isCompleted();
    }
    case IsOverdue: {
        if (incidence->type() != KCalendarCore::IncidenceBase::TypeTodo) {
            return false;
        }

        auto todo = incidence.staticCast<KCalendarCore::Todo>();
        return todo->isOverdue();
    }
    case IsReadOnly:
        return occurrence.readOnly;
    case IncidenceId:
        return incidence->uid();
    case IncidenceType:
        return incidence->type();
    case IncidenceTypeStr:
        return incidence->type() == KCalendarCore::Incidence::TypeTodo ? i18n("Task") : i18n(incidence->typeStr().constData());
    case IncidenceTypeIcon:
        return incidence->iconName();
    case IncidencePtr:
        return QVariant::fromValue(incidence);
    case IncidenceOccurrence:
        return QVariant::fromValue(occurrence);
    case CollectionIds:
        return QVariant::fromValue(occurrence.collectionIds);
    case CalendarColors:
        return QVariant::fromValue(occurrence.calendarColors);
    case Resizeable: {
        if (incidence->type() == KCalendarCore::IncidenceBase::TypeTodo) {
            auto todo = incidence.staticCast<KCalendarCore::Todo>();
            return todo->hasDueDate();
        }
        return true;
    }
    default:
        return {};
    }
}

void IncidenceOccurrenceModel::setCalendar(Akonadi::ETMCalendar::Ptr calendar)
{
    if (m_coreCalendar == calendar) {
        return;
    }
    m_coreCalendar = calendar;

    connect(m_coreCalendar->model(), &QAbstractItemModel::dataChanged, this, [this](const QModelIndex &first, const QModelIndex &last) {
        for (int row = first.row(); row <= last.row(); ++row) {
            const auto item = first.siblingAtRow(row).data(Akonadi::EntityTreeModel::ItemRole).value<Akonadi::Item>();
            if (item.hasPayload<KCalendarCore::Incidence::Ptr>()) {
                const auto incidence = item.payload<KCalendarCore::Incidence::Ptr>();
                if (incidence) {
                    m_changedUids.insert(incidence->uid());
                }
            }
        }
        scheduleReset();
    });
    connect(m_coreCalendar->model(), &QAbstractItemModel::rowsInserted, this, &IncidenceOccurrenceModel::scheduleReset);
    connect(m_coreCalendar->model(), &QAbstractItemModel::rowsRemoved, this, &IncidenceOccurrenceModel::scheduleReset);
    connect(m_coreCalendar->model(), &QAbstractItemModel::layoutChanged, this, &IncidenceOccurrenceModel::scheduleReset);
    connect(m_coreCalendar->model(), &QAbstractItemModel::modelReset, this, &IncidenceOccurrenceModel::scheduleReset);
    connect(m_coreCalendar->model(), &QAbstractItemModel::rowsMoved, this, &IncidenceOccurrenceModel::scheduleReset);
    connect(m_coreCalendar.get(), &Akonadi::ETMCalendar::collectionsRemoved, this, &IncidenceOccurrenceModel::scheduleReset);
    // The calendar model only has items, so color and rights changes are not in its dataChanged
    connect(m_coreCalendar.get(), &Akonadi::ETMCalendar::collectionChanged, this, &IncidenceOccurrenceModel::scheduleReset);

    Q_EMIT calendarChanged();

    scheduleReset();
}

Akonadi::ETMCalendar::Ptr IncidenceOccurrenceModel::calendar() const
{
    return m_coreCalendar;
}

std::pair<QDateTime, QDateTime> IncidenceOccurrenceModel::incidenceOccurrenceStartEnd(const QDateTime &ocStart, const KCalendarCore::Incidence::Ptr &incidence)
{
    auto start = ocStart;
    const auto end = incidence->endDateForStart(start);

    if (incidence->type() == KCalendarCore::Incidence::IncidenceType::TypeTodo) {
        KCalendarCore::Todo::Ptr todo = incidence.staticCast<KCalendarCore::Todo>();

        if (!start.isValid()) { // Todos are very likely not to have a set start date
            start = todo->dtDue();
        }
    }

    return {start, end};
}

bool IncidenceOccurrenceModel::incidencePassesFilter(const KCalendarCore::Incidence::Ptr &incidence)
{
    if (!mFilter || mFilter->tags().empty()) {
        return true;
    }

    const auto tags = mFilter->tags();
    return std::any_of(tags.cbegin(), tags.cend(), [&incidence](const QString &tag) {
        return incidence->categories().contains(tag);
    });
}

#include "moc_incidenceoccurrencemodel.cpp"
