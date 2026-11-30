// SPDX-FileCopyrightText: 2021 Claudio Cambra <claudio.cambra@gmail.com>
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "calendarmanager.h"
#include "models/attachmentsmodel.h"
#include "models/attendeesmodel.h"
#include "models/recurrenceexceptionsmodel.h"
#include "recurrencedata.h"

#include <Akonadi/CollectionIdentificationAttribute>
#include <Akonadi/Item>
#include <Akonadi/ItemFetchJob>
#include <Akonadi/ItemFetchScope>
#include <Akonadi/ItemMonitor>
#include <KFormat>
#include <QByteArray>
#include <QObject>
#include <QPointer>
#include <merkurokdatetime.h>
#include <qqmlintegration.h>

/**
 * This class is a wrapper for a KCalendarCore::Incidence::Ptr object.
 * We can use it to create new incidences, or create incidence pointers from
 * pre-existing incidences, to more cleanly pass around to our QML code
 * or to the CalendarManager, which handles the back-end stuff of
 * adding and editing the incidence in the collection of our choice.
 */

class IncidenceWrapper : public QObject, public Akonadi::ItemMonitor
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("")

    // Akonadi properties
    Q_PROPERTY(Akonadi::Item incidenceItem READ incidenceItem WRITE setIncidenceItem NOTIFY incidenceItemChanged)
    Q_PROPERTY(bool hasExternalChanges READ hasExternalChanges NOTIFY externalChangeChanged)
    Q_PROPERTY(bool incidenceDeleted READ incidenceDeleted NOTIFY externalChangeChanged)
    Q_PROPERTY(qint64 collectionId READ collectionId WRITE setCollectionId NOTIFY collectionIdChanged)

    // Incidence properties
    Q_PROPERTY(KCalendarCore::Incidence::Ptr incidencePtr READ incidencePtr WRITE setIncidencePtr NOTIFY incidencePtrChanged)
    Q_PROPERTY(KCalendarCore::Incidence::Ptr originalIncidencePtr READ originalIncidencePtr NOTIFY originalIncidencePtrChanged)
    Q_PROPERTY(int incidenceType READ incidenceType NOTIFY incidenceTypeChanged)
    Q_PROPERTY(QString incidenceTypeStr READ incidenceTypeStr NOTIFY incidenceTypeStrChanged)
    Q_PROPERTY(QString incidenceIconName READ incidenceIconName NOTIFY incidenceIconNameChanged)
    Q_PROPERTY(QString uid READ uid CONSTANT) // TODO: This needs to not be a CONSTANT

    Q_PROPERTY(QString parent READ parent WRITE setParent NOTIFY parentChanged)
    Q_PROPERTY(IncidenceWrapper *parentIncidence READ parentIncidence NOTIFY parentIncidenceChanged)
    Q_PROPERTY(QVariantList childIncidences READ childIncidences NOTIFY childIncidencesChanged)

    Q_PROPERTY(QString summary READ summary WRITE setSummary NOTIFY summaryChanged)
    Q_PROPERTY(QStringList categories READ categories WRITE setCategories NOTIFY categoriesChanged)
    Q_PROPERTY(QString description READ description WRITE setDescription NOTIFY descriptionChanged)
    Q_PROPERTY(QString location READ location WRITE setLocation NOTIFY locationChanged)
    Q_PROPERTY(bool hasGeo READ hasGeo CONSTANT) // TODO: This needs to not be a CONSTANT
    Q_PROPERTY(float geoLatitude READ geoLatitude CONSTANT) // TODO: This needs to not be a CONSTANT
    Q_PROPERTY(float geoLongitude READ geoLongitude CONSTANT) // TODO: This needs to not be a CONSTANT

    Q_PROPERTY(Merkuro::KDateTime incidenceStart READ incidenceStart WRITE setIncidenceStart NOTIFY incidenceStartChanged)
    Q_PROPERTY(Merkuro::KDateTime incidenceEnd READ incidenceEnd WRITE setIncidenceEnd NOTIFY incidenceEndChanged)
    Q_PROPERTY(QByteArray startTimeZone READ startTimeZone WRITE setStartTimeZone NOTIFY startTimeZoneChanged)
    Q_PROPERTY(QByteArray endTimeZone READ endTimeZone WRITE setEndTimeZone NOTIFY endTimeZoneChanged)
    Q_PROPERTY(int startTimeZoneUTCOffsetMins READ startTimeZoneUTCOffsetMins NOTIFY startTimeZoneUTCOffsetMinsChanged)
    Q_PROPERTY(int endTimeZoneUTCOffsetMins READ endTimeZoneUTCOffsetMins NOTIFY endTimeZoneUTCOffsetMinsChanged)
    Q_PROPERTY(KCalendarCore::Duration duration READ duration NOTIFY durationChanged)
    Q_PROPERTY(QString durationDisplayString READ durationDisplayString NOTIFY durationDisplayStringChanged)
    Q_PROPERTY(bool allDay READ allDay WRITE setAllDay NOTIFY allDayChanged)
    Q_PROPERTY(int priority READ priority WRITE setPriority NOTIFY priorityChanged)

    Q_PROPERTY(KCalendarCore::Recurrence *recurrence READ recurrence NOTIFY incidencePtrChanged)
    Q_PROPERTY(RecurrenceData recurrenceData READ recurrenceData NOTIFY recurrenceDataChanged)
    Q_PROPERTY(RecurrenceExceptionsModel *recurrenceExceptionsModel READ recurrenceExceptionsModel NOTIFY recurrenceExceptionsModelChanged)

    Q_PROPERTY(AttendeesModel *attendeesModel READ attendeesModel NOTIFY attendeesModelChanged)
    Q_PROPERTY(QVariantMap organizer READ organizer NOTIFY organizerChanged)
    Q_PROPERTY(uint organizerIdentity READ organizerIdentity WRITE setOrganizerIdentity NOTIFY organizerChanged)
    Q_PROPERTY(KCalendarCore::Attendee::List attendees READ attendees NOTIFY attendeesChanged)

    Q_PROPERTY(AttachmentsModel *attachmentsModel READ attachmentsModel NOTIFY attachmentsModelChanged)

    Q_PROPERTY(bool todoCompleted READ todoCompleted WRITE setTodoCompleted NOTIFY todoCompletedChanged)
    Q_PROPERTY(Merkuro::KDateTime todoCompletionDt READ todoCompletionDt NOTIFY todoCompletionDtChanged)
    Q_PROPERTY(int todoPercentComplete READ todoPercentComplete WRITE setTodoPercentComplete NOTIFY todoPercentCompleteChanged)

    Q_PROPERTY(QString googleConferenceUrl READ googleConferenceUrl NOTIFY googleConferenceUrlChanged)

public:
    enum RecurrenceIntervals {
        Daily,
        Weekly,
        Monthly,
        Yearly,
    };
    Q_ENUM(RecurrenceIntervals)

    enum IncidenceTypes {
        TypeEvent = KCalendarCore::IncidenceBase::TypeEvent,
        TypeTodo = KCalendarCore::IncidenceBase::TypeTodo,
        TypeJournal = KCalendarCore::IncidenceBase::TypeJournal,
    };
    Q_ENUM(IncidenceTypes)

    enum RecurrenceActions {
        AllOccurrences,
        SelectedOccurrence,
        FutureOccurrences,
    };
    Q_ENUM(RecurrenceActions)

    typedef QSharedPointer<IncidenceWrapper> Ptr;

    explicit IncidenceWrapper(CalendarManager *CalendarManager, QObject *parent = nullptr);
    ~IncidenceWrapper() override;

    void notifyDataChanged();

    [[nodiscard]] Akonadi::Item incidenceItem() const;
    void setIncidenceItem(const Akonadi::Item &incidenceItem);
    bool hasExternalChanges() const;
    bool incidenceDeleted() const;
    void recordExternalChange(const Akonadi::Item &item);
    void recordRemoval();
    bool reloadLatest();
    KCalendarCore::Incidence::Ptr incidencePtr() const;
    KCalendarCore::Incidence::Ptr originalIncidencePtr();
    [[nodiscard]] int incidenceType() const;
    [[nodiscard]] QString incidenceTypeStr() const;
    [[nodiscard]] QString incidenceIconName() const;
    [[nodiscard]] QString uid() const;
    [[nodiscard]] qint64 collectionId() const;
    void setCollectionId(qint64 collectionId);
    [[nodiscard]] QString parent() const;
    void setParent(const QString &parent);
    IncidenceWrapper *parentIncidence();
    QVariantList childIncidences() const;
    Q_INVOKABLE void loadChildIncidences();

    [[nodiscard]] QString summary() const;
    void setSummary(const QString &summary);
    [[nodiscard]] QStringList categories();
    void setCategories(const QStringList &categories);
    [[nodiscard]] QString description() const;
    void setDescription(const QString &description);
    [[nodiscard]] QString location() const;
    void setLocation(const QString &location);
    [[nodiscard]] bool hasGeo() const;
    [[nodiscard]] float geoLatitude() const;
    [[nodiscard]] float geoLongitude() const;

    [[nodiscard]] Merkuro::KDateTime incidenceStart() const;
    Q_INVOKABLE void setIncidenceStart(const Merkuro::KDateTime &incidenceStart, bool respectTimeZone = false);
    Q_INVOKABLE void setIncidenceStartDate(int day, int month, int year);
    Q_INVOKABLE void setIncidenceStartDate(const Merkuro::KDateTime &date);
    Q_INVOKABLE void setIncidenceStartTime(int hours, int minutes);
    [[nodiscard]] Merkuro::KDateTime incidenceEnd() const;
    Q_INVOKABLE void setIncidenceEnd(const Merkuro::KDateTime &incidenceEnd, bool respectTimeZone = false);
    Q_INVOKABLE void setIncidenceEndDate(int day, int month, int year);
    Q_INVOKABLE void setIncidenceEndDate(const Merkuro::KDateTime &date);
    Q_INVOKABLE void setIncidenceEndTime(int hours, int minutes);
    Q_INVOKABLE void setIncidenceTimeToNearestQuarterHour(bool setStartTime = true, bool setEndTime = true);
    [[nodiscard]] QByteArray startTimeZone() const;
    void setStartTimeZone(const QByteArray &timeZone);
    [[nodiscard]] QByteArray endTimeZone() const;
    void setEndTimeZone(const QByteArray &timeZone);
    [[nodiscard]] int startTimeZoneUTCOffsetMins();
    [[nodiscard]] int endTimeZoneUTCOffsetMins();
    [[nodiscard]] KCalendarCore::Duration duration() const;
    [[nodiscard]] QString durationDisplayString() const;
    [[nodiscard]] bool allDay() const;
    void setAllDay(bool allDay);
    [[nodiscard]] int priority() const;
    void setPriority(int priority);

    KCalendarCore::Recurrence *recurrence() const;
    RecurrenceData recurrenceData() const;
    Q_INVOKABLE void setRecurrenceDataItem(const QString &key, const QVariant &value);
    Q_INVOKABLE void setRecurrenceEndDate(int year, int month, int day);

    QVariantMap organizer();
    uint organizerIdentity() const;
    void setOrganizerIdentity(uint identityId);
    [[nodiscard]] KCalendarCore::Attendee::List attendees() const;

    AttendeesModel *attendeesModel();
    RecurrenceExceptionsModel *recurrenceExceptionsModel();
    AttachmentsModel *attachmentsModel();

    [[nodiscard]] bool todoCompleted() const;
    void setTodoCompleted(bool completed);
    [[nodiscard]] Merkuro::KDateTime todoCompletionDt();
    [[nodiscard]] int todoPercentComplete() const;
    void setTodoPercentComplete(int todoPercentComplete);

    Q_INVOKABLE void triggerEditMode();
    Q_INVOKABLE void setNewEvent();
    Q_INVOKABLE void setNewTodo();
    Q_INVOKABLE void addAlarms(const KCalendarCore::Alarm::List &alarms);
    Q_INVOKABLE bool hasReminders() const;
    Q_INVOKABLE void setRegularRecurrence(IncidenceWrapper::RecurrenceIntervals interval, int freq = 1);
    Q_INVOKABLE void setMonthlyPosRecurrence(short pos, int day);
    Q_INVOKABLE void setMonthlyDateRecurrence(int day);
    Q_INVOKABLE void setRecurrenceOccurrences(int occurrences);
    Q_INVOKABLE void clearRecurrences();

    Q_INVOKABLE void setCollection(const Akonadi::Collection &collection);

    [[nodiscard]] QString googleConferenceUrl();
Q_SIGNALS:
    void incidenceItemChanged();
    void externalChangeChanged();
    void incidencePtrChanged(KCalendarCore::Incidence::Ptr incidencePtr);
    void originalIncidencePtrChanged();
    void incidenceTypeChanged();
    void incidenceTypeStrChanged();
    void incidenceIconNameChanged();
    void collectionIdChanged();
    void parentChanged();
    void parentIncidenceChanged();
    void childIncidencesChanged();

    void summaryChanged();
    void categoriesChanged();
    void descriptionChanged();
    void locationChanged();

    void incidenceStartChanged();
    void incidenceEndChanged();
    void startTimeZoneChanged();
    void endTimeZoneChanged();
    void startTimeZoneUTCOffsetMinsChanged();
    void endTimeZoneUTCOffsetMinsChanged();
    void durationChanged();
    void durationDisplayStringChanged();
    void allDayChanged();
    void priorityChanged();

    void recurrenceDataChanged();
    void organizerChanged();
    void attendeesModelChanged();
    void recurrenceExceptionsModelChanged();
    void attachmentsModelChanged();

    void todoCompletedChanged();
    void todoCompletionDtChanged();
    void todoPercentCompleteChanged();
    void attendeesChanged();

    void googleConferenceUrlChanged();

protected:
    void itemChanged(const Akonadi::Item &item) override;
    void itemRemoved() override;

private:
    void setIncidencePtr(KCalendarCore::Incidence::Ptr incidencePtr);
    void setNewIncidence(KCalendarCore::Incidence::Ptr incidence);
    void updateParentIncidence();
    void resetChildIncidences();
    void cleanupChildIncidences();

    QPointer<CalendarManager> m_calendarManager = nullptr;

    // The editor's item snapshot is independent of the monitor's fetch cache.
    Akonadi::Item m_incidenceItem;
    Akonadi::Item m_externalItem;
    bool m_editing = false;
    bool m_incidenceDeleted = false;
    KCalendarCore::Incidence::Ptr m_incidence;
    KCalendarCore::Incidence::Ptr m_originalIncidence;
    qint64 m_collectionId = -1; // For when we want to edit, this is temporary
    AttendeesModel m_attendeesModel;
    RecurrenceExceptionsModel m_recurrenceExceptionsModel;
    AttachmentsModel m_attachmentsModel;

    KFormat m_format;
    Ptr m_parentIncidence;
    QVariantList m_childIncidences;
    bool m_childrenLoaded = false;
};
