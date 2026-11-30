// SPDX-FileCopyrightText: 2021 Claudio Cambra <claudio.cambra@gmail.com>
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "incidencewrapper.h"
#include "merkuro_calendar_debug.h"
#include "utils.h"
#include <KIdentityManagementCore/Identity>
#include <KIdentityManagementCore/IdentityManager>
#include <KLocalizedString>
#include <QBitArray>
#include <QJSValue>
#include <QSet>
#include <utility>

using namespace Qt::StringLiterals;
using namespace Qt::Literals::StringLiterals;

namespace
{
QTimeZone wallTimeZone(const QTimeZone &own, const QTimeZone &other)
{
    if (own.isValid()) {
        return own;
    }
    if (other.isValid()) {
        return other;
    }
    return QTimeZone::systemTimeZone();
}
}

IncidenceWrapper::IncidenceWrapper(CalendarManager *calendarManager, QObject *parent)
    : QObject(parent)
    , m_calendarManager(calendarManager)
{
    connect(this, &IncidenceWrapper::incidencePtrChanged, &m_attendeesModel, [this](KCalendarCore::Incidence::Ptr incidencePtr) {
        m_attendeesModel.setIncidencePtr(incidencePtr);
    });
    connect(this, &IncidenceWrapper::incidencePtrChanged, &m_recurrenceExceptionsModel, [this](KCalendarCore::Incidence::Ptr incidencePtr) {
        m_recurrenceExceptionsModel.setIncidencePtr(incidencePtr);
    });
    connect(this, &IncidenceWrapper::incidencePtrChanged, &m_attachmentsModel, [this](KCalendarCore::Incidence::Ptr incidencePtr) {
        m_attachmentsModel.setIncidencePtr(incidencePtr);
    });

    // Child relationships are maintained by the calendar, rather than by the item payload.
    if (m_calendarManager) {
        connect(m_calendarManager, &CalendarManager::calendarChanged, this, &IncidenceWrapper::resetChildIncidences);
        connect(m_calendarManager, &QObject::destroyed, this, &IncidenceWrapper::resetChildIncidences);
    }

    Akonadi::ItemFetchScope scope;
    scope.fetchFullPayload();
    scope.fetchAllAttributes();
    scope.setAncestorRetrieval(Akonadi::ItemFetchScope::Parent);
    setFetchScope(scope);

    setNewEvent();
}

IncidenceWrapper::~IncidenceWrapper()
{
    cleanupChildIncidences();
}

void IncidenceWrapper::notifyDataChanged()
{
    Q_EMIT incidenceTypeChanged();
    Q_EMIT incidenceTypeStrChanged();
    Q_EMIT incidenceIconNameChanged();
    Q_EMIT collectionIdChanged();
    Q_EMIT parentChanged();
    Q_EMIT parentIncidenceChanged();
    Q_EMIT summaryChanged();
    Q_EMIT categoriesChanged();
    Q_EMIT descriptionChanged();
    Q_EMIT locationChanged();
    Q_EMIT incidenceStartChanged();
    Q_EMIT incidenceEndChanged();
    Q_EMIT startTimeZoneChanged();
    Q_EMIT endTimeZoneChanged();
    Q_EMIT startTimeZoneUTCOffsetMinsChanged();
    Q_EMIT endTimeZoneUTCOffsetMinsChanged();
    Q_EMIT durationChanged();
    Q_EMIT durationDisplayStringChanged();
    Q_EMIT allDayChanged();
    Q_EMIT priorityChanged();
    Q_EMIT organizerChanged();
    Q_EMIT attendeesModelChanged();
    Q_EMIT recurrenceDataChanged();
    Q_EMIT recurrenceExceptionsModelChanged();
    Q_EMIT attachmentsModelChanged();
    Q_EMIT todoCompletedChanged();
    Q_EMIT todoCompletionDtChanged();
    Q_EMIT todoPercentCompleteChanged();
    Q_EMIT googleConferenceUrlChanged();
}

Akonadi::Item IncidenceWrapper::incidenceItem() const
{
    return m_incidenceItem;
}

void IncidenceWrapper::setIncidenceItem(const Akonadi::Item &incidenceItem)
{
    if (incidenceItem.hasPayload<KCalendarCore::Incidence::Ptr>()) {
        if (incidenceItem.id() != m_incidenceItem.id()) {
            m_editing = false;
        }
        const bool hadExternalChanges = hasExternalChanges();
        if (!m_editing || (!m_incidenceDeleted && incidenceItem.revision() >= m_externalItem.revision())) {
            m_externalItem = {};
            m_incidenceDeleted = false;
        }
        m_incidenceItem = incidenceItem;
        m_incidenceItem.setPayload<KCalendarCore::Incidence::Ptr>(
            KCalendarCore::Incidence::Ptr(incidenceItem.payload<KCalendarCore::Incidence::Ptr>()->clone()));
        setItem(incidenceItem);
        setIncidencePtr(KCalendarCore::Incidence::Ptr(incidenceItem.payload<KCalendarCore::Incidence::Ptr>()->clone()));

        if (hadExternalChanges != hasExternalChanges()) {
            Q_EMIT externalChangeChanged();
        }

        Q_EMIT incidenceItemChanged();
        Q_EMIT collectionIdChanged();
    } else {
        qCWarning(MERKURO_CALENDAR_LOG) << "This is not an incidence item.";
    }
}

bool IncidenceWrapper::hasExternalChanges() const
{
    return m_externalItem.isValid() || m_incidenceDeleted;
}

bool IncidenceWrapper::incidenceDeleted() const
{
    return m_incidenceDeleted;
}

void IncidenceWrapper::recordExternalChange(const Akonadi::Item &item)
{
    if (m_incidenceDeleted || item.id() != m_incidenceItem.id() || !item.hasPayload<KCalendarCore::Incidence::Ptr>()
        || item.revision() < m_incidenceItem.revision()
        || (item.revision() == m_incidenceItem.revision() && item.parentCollection().id() == m_incidenceItem.parentCollection().id())
        || (m_externalItem.isValid() && item.revision() < m_externalItem.revision())) {
        return;
    }
    m_externalItem = item;
    m_externalItem.setPayload<KCalendarCore::Incidence::Ptr>(KCalendarCore::Incidence::Ptr(item.payload<KCalendarCore::Incidence::Ptr>()->clone()));
    Q_EMIT externalChangeChanged();
}

void IncidenceWrapper::recordRemoval()
{
    if (m_incidenceDeleted) {
        return;
    }
    m_externalItem = {};
    m_incidenceDeleted = true;
    Q_EMIT externalChangeChanged();
}

bool IncidenceWrapper::reloadLatest()
{
    if (m_incidenceDeleted || !m_externalItem.hasPayload<KCalendarCore::Incidence::Ptr>()) {
        return false;
    }
    const auto latest = m_externalItem;
    m_collectionId = -1;
    setIncidenceItem(latest);
    return true;
}

KCalendarCore::Incidence::Ptr IncidenceWrapper::incidencePtr() const
{
    return m_incidence;
}

void IncidenceWrapper::setIncidencePtr(const KCalendarCore::Incidence::Ptr incidencePtr)
{
    m_incidence = incidencePtr;

    KCalendarCore::Incidence::Ptr originalIncidence(incidencePtr->clone());
    m_originalIncidence = originalIncidence;

    resetChildIncidences();

    Q_EMIT incidencePtrChanged(incidencePtr);
    Q_EMIT originalIncidencePtrChanged();
    notifyDataChanged();
}

KCalendarCore::Incidence::Ptr IncidenceWrapper::originalIncidencePtr()
{
    return m_originalIncidence;
}

int IncidenceWrapper::incidenceType() const
{
    return m_incidence->type();
}

QString IncidenceWrapper::incidenceTypeStr() const
{
    return m_incidence->type() == KCalendarCore::Incidence::TypeTodo ? i18n("Task") : i18n(m_incidence->typeStr().constData());
}

QString IncidenceWrapper::incidenceIconName() const
{
    return m_incidence->iconName();
}

QString IncidenceWrapper::uid() const
{
    return m_incidence->uid();
}

qint64 IncidenceWrapper::collectionId() const
{
    return m_collectionId < 0 ? m_incidenceItem.parentCollection().id() : m_collectionId;
}

void IncidenceWrapper::setCollectionId(qint64 collectionId)
{
    m_collectionId = collectionId;
    Q_EMIT collectionIdChanged();
}

QString IncidenceWrapper::parent() const
{
    return m_incidence->relatedTo();
}

void IncidenceWrapper::setParent(const QString &parent)
{
    m_incidence->setRelatedTo(parent);
    updateParentIncidence();
    Q_EMIT parentChanged();
}

IncidenceWrapper *IncidenceWrapper::parentIncidence()
{
    updateParentIncidence();
    return m_parentIncidence.data();
}

QVariantList IncidenceWrapper::childIncidences() const
{
    return m_childIncidences;
}

void IncidenceWrapper::loadChildIncidences()
{
    if (m_childrenLoaded) {
        return;
    }
    m_childrenLoaded = true;
    resetChildIncidences();
}

QString IncidenceWrapper::summary() const
{
    return m_incidence->summary();
}

void IncidenceWrapper::setSummary(const QString &summary)
{
    m_incidence->setSummary(summary);
    Q_EMIT summaryChanged();
}

QStringList IncidenceWrapper::categories()
{
    return m_incidence->categories();
}

void IncidenceWrapper::setCategories(const QStringList &categories)
{
    m_incidence->setCategories(categories);
    Q_EMIT categoriesChanged();
}

QString IncidenceWrapper::description() const
{
    return m_incidence->description();
}

void IncidenceWrapper::setDescription(const QString &description)
{
    if (m_incidence->description() == description) {
        return;
    }
    m_incidence->setDescription(description);
    Q_EMIT descriptionChanged();
}

QString IncidenceWrapper::location() const
{
    return m_incidence->location();
}

void IncidenceWrapper::setLocation(const QString &location)
{
    m_incidence->setLocation(location);
    Q_EMIT locationChanged();
}

bool IncidenceWrapper::hasGeo() const
{
    return m_incidence->hasGeo();
}

float IncidenceWrapper::geoLatitude() const
{
    return m_incidence->geoLatitude();
}

float IncidenceWrapper::geoLongitude() const
{
    return m_incidence->geoLongitude();
}

Merkuro::KDateTime IncidenceWrapper::incidenceStart() const
{
    return Merkuro::KDateTime(m_incidence->dtStart());
}

void IncidenceWrapper::setIncidenceStart(const Merkuro::KDateTime &incidenceStart, bool respectTimeZone)
{
    // Interpret wall times from QML in the start timezone unless the caller supplies the zone.
    const auto oldStart = this->incidenceStart().dateTime();

    if (respectTimeZone) {
        m_incidence->setDtStart(incidenceStart.dateTime());
    } else {
        QDateTime start;
        start.setTimeZone(wallTimeZone(this->incidenceStart().dateTime().timeZone(), this->incidenceEnd().dateTime().timeZone()));
        start.setDate(incidenceStart.date());
        start.setTime(incidenceStart.time());
        m_incidence->setDtStart(start);
    }

    // Do not update the incidence end
    //  - either if the current end is unset
    //  - or if it is set, but we are unsetting the start
    if (incidenceEnd().isValid() && incidenceStart.isValid()) {
        const auto oldStartEndDifference = oldStart.secsTo(incidenceEnd().dateTime());
        auto newEnd = this->incidenceStart().dateTime().addSecs(oldStartEndDifference);
        if (const auto endZone = incidenceEnd().timeZone(); endZone.isValid()) {
            newEnd = newEnd.toTimeZone(endZone);
        }
        setIncidenceEnd(Merkuro::KDateTime(newEnd), true);
    }

    Q_EMIT incidenceStartChanged();
    Q_EMIT durationChanged();
    Q_EMIT durationDisplayStringChanged();
}

void IncidenceWrapper::setIncidenceStartDate(int day, int month, int year)
{
    QDate date;
    date.setDate(year, month, day);

    auto newStart = incidenceStart();
    QDateTime start = newStart.dateTime();
    start.setDate(date);
    newStart.setDateTime(start);

    setIncidenceStart(newStart, true);
}

void IncidenceWrapper::setIncidenceStartDate(const Merkuro::KDateTime &date)
{
    setIncidenceStartDate(date.day(), date.month(), date.year());
}

void IncidenceWrapper::setIncidenceStartTime(int hours, int minutes)
{
    QTime time;
    time.setHMS(hours, minutes, 0);

    auto newStart = incidenceStart();
    QDateTime start = newStart.dateTime();
    start.setTime(time);
    newStart.setDateTime(start);

    setIncidenceStart(newStart, true);
}

Merkuro::KDateTime IncidenceWrapper::incidenceEnd() const
{
    if (m_incidence->type() == KCalendarCore::Incidence::IncidenceType::TypeEvent) {
        KCalendarCore::Event::Ptr event = m_incidence.staticCast<KCalendarCore::Event>();
        return Merkuro::KDateTime(event->dtEnd());
    } else if (m_incidence->type() == KCalendarCore::Incidence::IncidenceType::TypeTodo) {
        KCalendarCore::Todo::Ptr todo = m_incidence.staticCast<KCalendarCore::Todo>();
        return Merkuro::KDateTime(todo->dtDue());
    }
    return Merkuro::KDateTime{};
}

void IncidenceWrapper::setIncidenceEnd(const Merkuro::KDateTime &incidenceEnd, bool respectTimeZone)
{
    QDateTime end;
    if (respectTimeZone) {
        end = incidenceEnd.dateTime();
    } else {
        const auto date = incidenceEnd.date();
        const auto time = incidenceEnd.time();
        end.setTimeZone(wallTimeZone(this->incidenceEnd().dateTime().timeZone(), this->incidenceStart().dateTime().timeZone()));
        end.setDate(date);
        end.setTime(time);
    }

    if (m_incidence->type() == KCalendarCore::Incidence::IncidenceType::TypeEvent) {
        KCalendarCore::Event::Ptr event = m_incidence.staticCast<KCalendarCore::Event>();
        event->setDtEnd(end);
    } else if (m_incidence->type() == KCalendarCore::Incidence::IncidenceType::TypeTodo) {
        KCalendarCore::Todo::Ptr todo = m_incidence.staticCast<KCalendarCore::Todo>();
        todo->setDtDue(end);
    } else {
        qCWarning(MERKURO_CALENDAR_LOG) << "Unknown incidence type";
    }
    Q_EMIT incidenceEndChanged();
    Q_EMIT durationChanged();
    Q_EMIT durationDisplayStringChanged();
}

void IncidenceWrapper::setIncidenceEndDate(int day, int month, int year)
{
    QDate date;
    date.setDate(year, month, day);

    auto newEnd = incidenceEnd();
    QDateTime end = newEnd.dateTime();
    end.setDate(date);
    newEnd.setDateTime(end);

    setIncidenceEnd(newEnd, true);
}

void IncidenceWrapper::setIncidenceEndDate(const Merkuro::KDateTime &date)
{
    setIncidenceEndDate(date.day(), date.month(), date.year());
}

void IncidenceWrapper::setIncidenceEndTime(int hours, int minutes)
{
    QTime time;
    time.setHMS(hours, minutes, 0);

    auto newEnd = incidenceEnd();
    QDateTime end = newEnd.dateTime();
    end.setTime(time);
    newEnd.setDateTime(end);

    setIncidenceEnd(newEnd, true);
}

void IncidenceWrapper::setIncidenceTimeToNearestQuarterHour(bool setStartTime, bool setEndTime)
{
    const int now = QDateTime::currentSecsSinceEpoch();
    const int quarterHourInSecs = 15 * 60;
    const int secsToSet = now + (quarterHourInSecs - now % quarterHourInSecs);
    QDateTime startDateTime = QDateTime::currentDateTime();
    startDateTime.setSecsSinceEpoch(secsToSet);
    const Merkuro::KDateTime startTime(startDateTime);
    if (setStartTime) {
        setIncidenceStart(startTime, true);
    }
    if (setEndTime) {
        setIncidenceEnd(startTime.addSecs(3600), true);
    }
}

QByteArray IncidenceWrapper::startTimeZone() const
{
    const auto start = incidenceStart().dateTime();
    // A floating datetime carries no timezone of its own to report.
    return start.timeSpec() == Qt::LocalTime ? QByteArray{} : start.timeZone().id();
}

void IncidenceWrapper::setStartTimeZone(const QByteArray &timeZone)
{
    const auto zone = QTimeZone(timeZone);
    if (!zone.isValid()) {
        qCWarning(MERKURO_CALENDAR_LOG) << "Ignoring invalid timezone:" << timeZone;
        return;
    }

    // Changing the start zone keeps both wall times.
    auto start = incidenceStart();
    if (start.isValid()) {
        start.setTimeZone(zone);
        m_incidence->setDtStart(start.dateTime());
        Q_EMIT incidenceStartChanged();
        Q_EMIT durationChanged();
        Q_EMIT durationDisplayStringChanged();
    }

    Q_EMIT startTimeZoneChanged();
    Q_EMIT startTimeZoneUTCOffsetMinsChanged();
}

QByteArray IncidenceWrapper::endTimeZone() const
{
    const auto end = incidenceEnd().dateTime();
    // A floating datetime carries no timezone of its own to report.
    return end.timeSpec() == Qt::LocalTime ? QByteArray{} : end.timeZone().id();
}

void IncidenceWrapper::setEndTimeZone(const QByteArray &timeZone)
{
    const auto zone = QTimeZone(timeZone);
    if (!zone.isValid()) {
        qCWarning(MERKURO_CALENDAR_LOG) << "Ignoring invalid timezone:" << timeZone;
        return;
    }

    auto end = incidenceEnd();
    if (end.isValid()) {
        end.setTimeZone(zone);
        setIncidenceEnd(end, true);
    }

    Q_EMIT endTimeZoneChanged();
    Q_EMIT endTimeZoneUTCOffsetMinsChanged();
}

int IncidenceWrapper::startTimeZoneUTCOffsetMins()
{
    return incidenceStart().dateTime().offsetFromUtc() / 60;
}

int IncidenceWrapper::endTimeZoneUTCOffsetMins()
{
    return incidenceEnd().dateTime().offsetFromUtc() / 60;
}

KCalendarCore::Duration IncidenceWrapper::duration() const
{
    return m_incidence->duration();
}

QString IncidenceWrapper::durationDisplayString() const
{
    return CalendarUtils::formatSpelloutDuration(duration(), m_format, allDay());
}

bool IncidenceWrapper::allDay() const
{
    return m_incidence->allDay();
}

void IncidenceWrapper::setAllDay(bool allDay)
{
    m_incidence->setAllDay(allDay);
    Q_EMIT allDayChanged();
}

int IncidenceWrapper::priority() const
{
    return m_incidence->priority();
}

void IncidenceWrapper::setPriority(int priority)
{
    m_incidence->setPriority(priority);
    Q_EMIT priorityChanged();
}

KCalendarCore::Recurrence *IncidenceWrapper::recurrence() const
{
    return m_incidence->recurrence();
}

RecurrenceData IncidenceWrapper::recurrenceData() const
{
    return RecurrenceData(m_incidence->recurrence());
}

void IncidenceWrapper::setRecurrenceEndDate(int year, int month, int day)
{
    const QDate date(year, month, day);
    if (!date.isValid()) {
        return;
    }
    m_incidence->recurrence()->setDuration(0);
    m_incidence->recurrence()->setEndDate(date);
    Q_EMIT recurrenceDataChanged();
}

void IncidenceWrapper::setRecurrenceDataItem(const QString &key, const QVariant &value)
{
    const auto map = recurrenceData();
    if (key == QLatin1StringView("weekdays") && value.canConvert<QJSValue>()) {
        auto jsval = value.value<QJSValue>();

        if (!jsval.isArray()) {
            return;
        }

        auto vlist = jsval.toVariant().value<QVariantList>();
        QBitArray days(7);

        for (int i = 0; i < vlist.size(); i++) {
            days[i] = vlist[i].toBool();
        }

        KCalendarCore::RecurrenceRule *rrule = m_incidence->recurrence()->defaultRRule();
        QList<KCalendarCore::RecurrenceRule::WDayPos> positions;

        for (int i = 0; i < 7; ++i) {
            if (days.testBit(i)) {
                KCalendarCore::RecurrenceRule::WDayPos p(0, i + 1);
                positions.append(p);
            }
        }

        rrule->setByDays(positions);
        m_incidence->recurrence()->updated();

    } else if (key == QLatin1StringView("duration")) {
        m_incidence->recurrence()->setDuration(value.toInt());

    } else if (key == QLatin1StringView("frequency")) {
        m_incidence->recurrence()->setFrequency(value.toInt());

    } else if ((key == QLatin1StringView("startDateTime") || key == QLatin1StringView("endDateTime"))
               && (value.canConvert<Merkuro::KDateTime>() || value.toDateTime().isValid())) {
        const auto dt = value.canConvert<Merkuro::KDateTime>() ? value.value<Merkuro::KDateTime>() : Merkuro::KDateTime(value.toDateTime());
        QDateTime adjustedDt;
        adjustedDt.setTimeZone(incidenceEnd().timeZone());
        adjustedDt.setDate(dt.date());
        adjustedDt.setTime(dt.time());

        if (key == QLatin1StringView("startDateTime")) {
            m_incidence->recurrence()->setStartDateTime(adjustedDt, false);

        } else if (key == QLatin1StringView("endDateTime")) {
            if (adjustedDt.isValid()) {
                m_incidence->recurrence()->setDuration(0);
            }
            m_incidence->recurrence()->setEndDateTime(adjustedDt);
        }

    } else if (key == QLatin1StringView("allDay")) {
        m_incidence->recurrence()->setAllDay(value.toBool());

    } else if (key == QLatin1StringView("monthDays") && value.canConvert<QList<int>>()) {
        m_incidence->recurrence()->setMonthlyDate(value.value<QList<int>>());

    } else if (key == QLatin1StringView("yearDays") && value.canConvert<QList<int>>()) {
        m_incidence->recurrence()->setYearlyDay(value.value<QList<int>>());

    } else if (key == QLatin1StringView("yearDates") && value.canConvert<QList<int>>()) {
        m_incidence->recurrence()->setYearlyDate(value.value<QList<int>>());

    } else if (key == QLatin1StringView("yearMonths") && value.canConvert<QList<int>>()) {
        m_incidence->recurrence()->setYearlyMonth(value.value<QList<int>>());

    } else if (key == QLatin1StringView("monthPositions") && value.canConvert<QList<MonthPosition>>()) {
        QList<KCalendarCore::RecurrenceRule::WDayPos> newMonthPositions;
        const auto values = value.value<QList<MonthPosition>>();
        for (const auto &pos : values) {
            KCalendarCore::RecurrenceRule::WDayPos newPos;
            newPos.setDay(pos.day);
            newPos.setPos(pos.pos);
            newMonthPositions.append(newPos);
        }

        m_incidence->recurrence()->setMonthlyPos(newMonthPositions);
    } else {
        qWarning() << "setting" << key << "is not supported";
        Q_ASSERT(false);
    }
    Q_EMIT recurrenceDataChanged();
}

QString IncidenceWrapper::googleConferenceUrl()
{
    return m_incidence->customProperty("LIBKGAPI", "EventHangoutLink");
}

QVariantMap IncidenceWrapper::organizer()
{
    auto organizerPerson = m_incidence->organizer();
    return QVariantMap{{u"name"_s, organizerPerson.name()}, {u"email"_s, organizerPerson.email()}, {u"fullName"_s, organizerPerson.fullName()}};
}

uint IncidenceWrapper::organizerIdentity() const
{
    const auto manager = KIdentityManagementCore::IdentityManager::self();
    for (const auto &identity : *manager) {
        if (identity.primaryEmailAddress() == m_incidence->organizer().email()) {
            return identity.uoid();
        }
    }
    return 0;
}

void IncidenceWrapper::setOrganizerIdentity(uint identityId)
{
    const auto &identity = KIdentityManagementCore::IdentityManager::self()->identityForUoid(identityId);
    if (identity.isNull()) {
        return;
    }
    const KCalendarCore::Person organizer(identity.fullName(), identity.primaryEmailAddress());
    if (m_incidence->organizer() == organizer) {
        return;
    }
    m_incidence->setOrganizer(organizer);
    Q_EMIT organizerChanged();
}

KCalendarCore::Attendee::List IncidenceWrapper::attendees() const
{
    return m_incidence->attendees();
}

AttendeesModel *IncidenceWrapper::attendeesModel()
{
    return &m_attendeesModel;
}

RecurrenceExceptionsModel *IncidenceWrapper::recurrenceExceptionsModel()
{
    return &m_recurrenceExceptionsModel;
}

AttachmentsModel *IncidenceWrapper::attachmentsModel()
{
    return &m_attachmentsModel;
}

bool IncidenceWrapper::todoCompleted() const
{
    if (m_incidence->type() != KCalendarCore::IncidenceBase::TypeTodo) {
        return false;
    }

    auto todo = m_incidence.staticCast<KCalendarCore::Todo>();
    return todo->isCompleted();
}

void IncidenceWrapper::setTodoCompleted(bool completed)
{
    if (m_incidence->type() != KCalendarCore::IncidenceBase::TypeTodo) {
        return;
    }

    auto todo = m_incidence.staticCast<KCalendarCore::Todo>();
    todo->setCompleted(completed);

    Q_EMIT todoCompletionDtChanged();
    Q_EMIT todoPercentCompleteChanged();
    Q_EMIT incidenceIconNameChanged();
    Q_EMIT todoCompletedChanged();
}

Merkuro::KDateTime IncidenceWrapper::todoCompletionDt()
{
    if (m_incidence->type() != KCalendarCore::IncidenceBase::TypeTodo) {
        return Merkuro::KDateTime{};
    }

    auto todo = m_incidence.staticCast<KCalendarCore::Todo>();
    return Merkuro::KDateTime(todo->completed());
}

int IncidenceWrapper::todoPercentComplete() const
{
    if (m_incidence->type() != KCalendarCore::IncidenceBase::TypeTodo) {
        return 0;
    }

    auto todo = m_incidence.staticCast<KCalendarCore::Todo>();
    return todo->percentComplete();
}

void IncidenceWrapper::setTodoPercentComplete(int todoPercentComplete)
{
    if (m_incidence->type() != KCalendarCore::IncidenceBase::TypeTodo) {
        return;
    }

    auto todo = m_incidence.staticCast<KCalendarCore::Todo>();
    todo->setPercentComplete(todoPercentComplete);

    Q_EMIT todoPercentCompleteChanged();

    if (todoPercentComplete < 100 && todoCompleted()) {
        setTodoCompleted(false);
    }

    Q_EMIT todoCompletedChanged();
}

void IncidenceWrapper::triggerEditMode() // You edit a clone so that the original ptr isn't messed with
{
    if (m_editing) {
        return;
    }
    m_editing = true;
    setIncidenceItem(m_incidenceItem);
}

static int nearestQuarterHour(int secsSinceEpoch)
{
    const int quarterHourInSecs = 60 * 15;
    return secsSinceEpoch + (quarterHourInSecs - secsSinceEpoch % quarterHourInSecs);
}

void IncidenceWrapper::setNewEvent()
{
    auto event = KCalendarCore::Event::Ptr(new KCalendarCore::Event);
    QDateTime start;
    start.setSecsSinceEpoch(nearestQuarterHour(QDateTime::currentSecsSinceEpoch()));
    event->setDtStart(start);
    event->setDtEnd(start.addSecs(60 * 60));

    KCalendarCore::Alarm::Ptr alarm(new KCalendarCore::Alarm(event.get()));
    alarm->setEnabled(true);
    alarm->setType(KCalendarCore::Alarm::Display);
    alarm->setStartOffset(-1 * 15 * 60); // 15 minutes

    event->addAlarm(alarm);

    setNewIncidence(event);
}

void IncidenceWrapper::setNewTodo()
{
    auto todo = KCalendarCore::Todo::Ptr(new KCalendarCore::Todo);
    setNewIncidence(todo);
}

void IncidenceWrapper::setNewIncidence(KCalendarCore::Incidence::Ptr incidence)
{
    const auto &identity = KIdentityManagementCore::IdentityManager::self()->defaultIdentity();
    incidence->setOrganizer(KCalendarCore::Person(identity.fullName(), identity.primaryEmailAddress()));
    m_editing = false;
    Akonadi::Item incidenceItem;
    incidenceItem.setPayload<KCalendarCore::Incidence::Ptr>(incidence);
    setIncidenceItem(incidenceItem);
}

// Parent wrappers are still resolved on demand. Child caches avoid expanding a
// relationship back to a wrapper already present in their QObject ownership chain.
void IncidenceWrapper::updateParentIncidence()
{
    if (!m_incidence) {
        return;
    }

    if (!parent().isEmpty() && (!m_parentIncidence || m_parentIncidence->uid() != parent())) {
        m_parentIncidence.reset(new IncidenceWrapper(m_calendarManager, this));
        m_parentIncidence->setIncidenceItem(m_calendarManager->incidenceItem(parent()));
        Q_EMIT parentIncidenceChanged();
    }
}

void IncidenceWrapper::resetChildIncidences()
{
    if (!m_childrenLoaded) {
        return;
    }
    QHash<Akonadi::Item::Id, IncidenceWrapper *> existing;
    for (const auto &child : std::as_const(m_childIncidences)) {
        auto wrapper = child.value<IncidenceWrapper *>();
        existing.insert(wrapper->incidenceItem().id(), wrapper);
    }

    QVariantList children;
    if (m_incidenceItem.isValid() && m_incidence && m_calendarManager && m_calendarManager->calendar()) {
        const auto incidences = m_calendarManager->childIncidences(uid());
        QSet<Akonadi::Item::Id> seen;
        for (const auto &incidence : incidences) {
            // Malformed RELATED-TO cycles must not recursively create wrappers.
            bool cyclic = false;
            for (auto ancestor = this; ancestor;) {
                if (ancestor->uid() == incidence->uid()) {
                    cyclic = true;
                    break;
                }
                auto owner = qobject_cast<IncidenceWrapper *>(ancestor->QObject::parent());
                // A separately resolved parent starts a new child tree. Its owning
                // wrapper is a legitimate child, rather than a RELATED-TO cycle.
                if (owner && owner->m_parentIncidence.data() == ancestor) {
                    break;
                }
                ancestor = owner;
            }
            if (cyclic) {
                continue;
            }
            const auto item = m_calendarManager->incidenceItem(incidence);
            if (!item.isValid() || !item.hasPayload<KCalendarCore::Incidence::Ptr>() || seen.contains(item.id())) {
                continue;
            }
            seen.insert(item.id());
            auto wrapper = existing.take(item.id());
            if (!wrapper) {
                wrapper = new IncidenceWrapper(m_calendarManager, this);
                wrapper->setIncidenceItem(item);
            }
            // Existing wrappers receive payload updates through their own ItemMonitor.
            children.append(QVariant::fromValue(wrapper));
        }
    }

    if (children != m_childIncidences) {
        m_childIncidences = children;
        Q_EMIT childIncidencesChanged();
    }
    // Notify views before disposing of wrappers that are no longer in the list.
    for (auto wrapper : std::as_const(existing)) {
        wrapper->deleteLater();
    }
}

void IncidenceWrapper::cleanupChildIncidences()
{
    while (!m_childIncidences.isEmpty()) {
        const auto incidence = m_childIncidences.takeFirst();
        const auto incidencePtr = incidence.value<IncidenceWrapper *>();

        delete incidencePtr;
    }
}

bool IncidenceWrapper::hasReminders() const
{
    return !m_incidence->alarms().isEmpty();
}

void IncidenceWrapper::addAlarms(const KCalendarCore::Alarm::List &alarms)
{
    for (int i = 0; i < alarms.size(); i++) {
        m_incidence->addAlarm(alarms[i]);
    }
}

void IncidenceWrapper::setRegularRecurrence(IncidenceWrapper::RecurrenceIntervals interval, int freq)
{
    switch (interval) {
    case Daily:
        m_incidence->recurrence()->setDaily(freq);
        Q_EMIT recurrenceDataChanged();
        return;
    case Weekly:
        m_incidence->recurrence()->setWeekly(freq);
        Q_EMIT recurrenceDataChanged();
        return;
    case Monthly:
        m_incidence->recurrence()->setMonthly(freq);
        Q_EMIT recurrenceDataChanged();
        return;
    case Yearly:
        m_incidence->recurrence()->setYearly(freq);
        Q_EMIT recurrenceDataChanged();
        return;
    default:
        qCWarning(MERKURO_CALENDAR_LOG) << "Unknown interval for recurrence" << interval;
        return;
    }
}

void IncidenceWrapper::setMonthlyPosRecurrence(short pos, int day)
{
    if (pos < -5 || pos > 5 || day < 0 || day > 6) {
        return;
    }
    auto recurrence = m_incidence->recurrence();
    recurrence->setMonthly(recurrence->frequency());
    recurrence->setMonthlyDate({});
    recurrence->setMonthlyPos({KCalendarCore::RecurrenceRule::WDayPos(pos, day + 1)});
    Q_EMIT recurrenceDataChanged();
}

void IncidenceWrapper::setMonthlyDateRecurrence(int day)
{
    if (day < 1 || day > 31) {
        return;
    }
    auto recurrence = m_incidence->recurrence();
    recurrence->setMonthly(recurrence->frequency());
    recurrence->setMonthlyPos({});
    recurrence->setMonthlyDate({day});
    Q_EMIT recurrenceDataChanged();
}

void IncidenceWrapper::setRecurrenceOccurrences(int occurrences)
{
    m_incidence->recurrence()->setDuration(occurrences);
    Q_EMIT recurrenceDataChanged();
}

void IncidenceWrapper::clearRecurrences()
{
    m_incidence->recurrence()->clear();
    Q_EMIT recurrenceDataChanged();
}

void IncidenceWrapper::itemChanged(const Akonadi::Item &item)
{
    if (m_editing) {
        recordExternalChange(item);
        return;
    }
    if (item.hasPayload<KCalendarCore::Incidence::Ptr>()) {
        qCDebug(MERKURO_CALENDAR_LOG) << item.payload<KCalendarCore::Incidence::Ptr>()->summary() << item.parentCollection().id();
        setIncidenceItem(item);
    }
}

void IncidenceWrapper::itemRemoved()
{
    if (m_incidenceItem.isValid()) {
        recordRemoval();
    }
}

// TODO remove with 22.08, won't be needed anymore
void IncidenceWrapper::setCollection(const Akonadi::Collection &collection)
{
    setCollectionId(collection.id());
}

#ifndef UNITY_CMAKE_SUPPORT
Q_DECLARE_METATYPE(KCalendarCore::Incidence::Ptr)
#endif

#include "moc_incidencewrapper.cpp"
