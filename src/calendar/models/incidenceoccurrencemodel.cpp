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
#include <Akonadi/CollectionColorAttribute>
#include <Akonadi/EntityTreeModel>
#include <KCalendarCore/OccurrenceIterator>
#include <KConfigGroup>
#include <KLocalizedString>
#include <KSharedConfig>

#include <algorithm>
using namespace Qt::Literals::StringLiterals;
IncidenceOccurrenceModel::IncidenceOccurrenceModel(QObject *parent)
    : QAbstractListModel(parent)
    , m_coreCalendar(nullptr)
{
    m_resetThrottlingTimer.setSingleShot(true);
    QObject::connect(&m_resetThrottlingTimer, &QTimer::timeout, this, &IncidenceOccurrenceModel::resetFromSource);

    KSharedConfig::Ptr config = KSharedConfig::openConfig();
    KConfigGroup rColorsConfig(config, u"Resources Colors"_s);
    m_colorWatcher = KConfigWatcher::create(config);

    // This is quite slow; would be nice to find a quicker way
    connect(m_colorWatcher.data(), &KConfigWatcher::configChanged, this, &IncidenceOccurrenceModel::resetFromSource);
}

void IncidenceOccurrenceModel::setStart(const Merkuro::KDateTime &start)
{
    if (start.date() == mStart) {
        return;
    }

    mStart = start.date();
    mEnd = mStart.addDays(mLength);
    clearOccurrences();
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
    clearOccurrences();
    Q_EMIT lengthChanged();

    scheduleReset();
}

void IncidenceOccurrenceModel::clearOccurrences()
{
    // The occurrences of the previous range must not be shown until the new range is loaded
    if (m_incidences.isEmpty()) {
        return;
    }
    beginResetModel();
    m_incidences.clear();
    endResetModel();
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

    loadColors();

    beginResetModel();

    m_incidences.clear();

    QHash<qint64, QColor> collectionColors;

    KCalendarCore::OccurrenceIterator occurrenceIterator(*m_coreCalendar, QDateTime(mStart, {0, 0, 0}), QDateTime(mEnd, {12, 59, 59}));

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
        auto colorIt = collectionColors.constFind(collectionId);
        if (colorIt == collectionColors.cend()) {
            colorIt = collectionColors.insert(collectionId, getCollectionColor(collectionId));
        }
        const auto collectionColor = *colorIt;
        const Occurrence occurrence{
            .start = start,
            .end = end,
            .incidence = incidence,
            .color = incidence->color().isEmpty() ? collectionColor : QColor(incidence->color()),
            .collectionId = collectionId,
            .allDay = incidence->allDay(),
            .collectionIds = {collectionId},
            .calendarColor = collectionColor,
            .recurrenceId = occurrenceIterator.recurrenceId(),
        };

        m_incidences.append(occurrence);
    }

    m_incidences = mergeOccurrences(m_incidences);

    endResetModel();

    setLoading(false);
}

// Copies of an event share its scheduling ID (the iTIP UID); their internal UIDs differ.
// Only events from different calendars are merged. The main copy is a writable one if
// there is one, and the row stays where its earliest copy was.
QList<IncidenceOccurrenceModel::Occurrence> IncidenceOccurrenceModel::mergeOccurrences(const QList<Occurrence> &occurrences)
{
    const auto keyFor = [](const Occurrence &occurrence) -> QString {
        // All-day events compare by date, whatever their time zone
        const auto point = [&occurrence](const QDateTime &dateTime) {
            if (!dateTime.isValid()) {
                return QString();
            }
            return occurrence.allDay ? dateTime.date().toString(Qt::ISODate) : QString::number(dateTime.toMSecsSinceEpoch());
        };
        return QStringList{occurrence.incidence->schedulingID(), point(occurrence.recurrenceId), point(occurrence.start)}.join(QChar(0x1f));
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

    if (groups.size() == occurrences.size()) {
        return occurrences; // Nothing to merge
    }

    QList<Occurrence> merged;
    merged.reserve(groups.size());
    for (auto members : std::as_const(groups)) {
        if (members.size() == 1) {
            merged.append(occurrences.at(members.first()));
            continue;
        }

        std::stable_sort(members.begin(), members.end(), [&occurrences](qsizetype a, qsizetype b) {
            const auto &occurrenceA = occurrences.at(a);
            const auto &occurrenceB = occurrences.at(b);
            const bool readOnlyA = occurrenceA.incidence->isReadOnly();
            const bool readOnlyB = occurrenceB.incidence->isReadOnly();
            if (readOnlyA != readOnlyB) {
                return !readOnlyA;
            }
            return occurrenceA.collectionId < occurrenceB.collectionId;
        });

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

QColor IncidenceOccurrenceModel::getCollectionColor(qint64 collectionId)
{
    const auto collection = m_coreCalendar->collection(collectionId);
    if (collection.hasAttribute<Akonadi::CollectionColorAttribute>()) {
        const auto colorAttr = collection.attribute<Akonadi::CollectionColorAttribute>();
        if (colorAttr && colorAttr->color().isValid()) {
            m_colors[collectionId] = colorAttr->color();
            return colorAttr->color();
        }
    }
    return m_colors.value(collectionId);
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
    case IsReadOnly: {
        const auto collection = m_coreCalendar->collection(occurrence.collectionId);
        return collection.rights().testFlag(Akonadi::Collection::ReadOnly);
    }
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

    connect(m_coreCalendar->model(), &QAbstractItemModel::dataChanged, this, &IncidenceOccurrenceModel::scheduleReset);
    connect(m_coreCalendar->model(), &QAbstractItemModel::rowsInserted, this, &IncidenceOccurrenceModel::scheduleReset);
    connect(m_coreCalendar->model(), &QAbstractItemModel::rowsRemoved, this, &IncidenceOccurrenceModel::scheduleReset);
    connect(m_coreCalendar->model(), &QAbstractItemModel::layoutChanged, this, &IncidenceOccurrenceModel::scheduleReset);
    connect(m_coreCalendar->model(), &QAbstractItemModel::modelReset, this, &IncidenceOccurrenceModel::scheduleReset);
    connect(m_coreCalendar->model(), &QAbstractItemModel::rowsMoved, this, &IncidenceOccurrenceModel::scheduleReset);
    connect(m_coreCalendar.get(), &Akonadi::ETMCalendar::collectionsRemoved, this, &IncidenceOccurrenceModel::scheduleReset);

    Q_EMIT calendarChanged();

    scheduleReset();
}

Akonadi::ETMCalendar::Ptr IncidenceOccurrenceModel::calendar() const
{
    return m_coreCalendar;
}

void IncidenceOccurrenceModel::loadColors()
{
    KSharedConfig::Ptr config = KSharedConfig::openConfig();
    KConfigGroup rColorsConfig(config, u"Resources Colors"_s);
    const QStringList colorKeyList = rColorsConfig.keyList();

    for (const QString &key : colorKeyList) {
        const auto keyId = key.toLong();
        QColor color = rColorsConfig.readEntry(key, QColor("blue"));
        m_colors[keyId] = color;
    }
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
