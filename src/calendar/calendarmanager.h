// SPDX-FileCopyrightText: 2021 Carl Schwan <carlschwan@kde.org>
// SPDX-FileCopyrightText: 2021 Claudio Cambra <claudio.cambra@gmail.com>
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <QObject>

#include <Akonadi/ETMCalendar>
#include <Akonadi/IncidenceChanger>

#include "calendarconfig.h"
#include <Akonadi/CollectionFilterProxyModel>
#include <Akonadi/SearchCollectionHelper>
#include <KConfigWatcher>
#include <merkurokdatetime.h>

#include <qqmlintegration.h>

class IncidenceWrapper;
class CalendarIncidenceJob;

namespace Akonadi
{
class ETMViewStateSaver;
class EntityRightsFilterModel;
}

class KDescendantsProxyModel;
class KCheckableProxyModel;
class QAbstractProxyModel;
class QAbstractItemModel;
class ColorProxyModel;

class UndoRedoData
{
    Q_GADGET
    QML_VALUE_TYPE(undoRedoData)
    QML_UNCREATABLE("")

    Q_PROPERTY(bool undoAvailable MEMBER undoAvailable)
    Q_PROPERTY(bool redoAvailable MEMBER redoAvailable)
    Q_PROPERTY(QString nextUndoDescription MEMBER nextUndoDescription)
    Q_PROPERTY(QString nextRedoDescription MEMBER nextRedoDescription)

public:
    bool undoAvailable;
    bool redoAvailable;
    QString nextUndoDescription;
    QString nextRedoDescription;
};

class CalendarManager : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_MOC_INCLUDE("calendarincidencejob.h")

    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(QAbstractProxyModel *collections READ collections CONSTANT)
    Q_PROPERTY(QAbstractItemModel *todoCollections READ todoCollections CONSTANT)
    Q_PROPERTY(QAbstractItemModel *viewCollections READ viewCollections CONSTANT)
    Q_PROPERTY(QList<qint64> enabledTodoCollections READ enabledTodoCollections NOTIFY enabledTodoCollectionsChanged)
    Q_PROPERTY(Akonadi::CollectionFilterProxyModel *allCalendars READ allCalendars CONSTANT)
    Q_PROPERTY(Akonadi::ETMCalendar::Ptr calendar READ calendar CONSTANT)
    Q_PROPERTY(Akonadi::IncidenceChanger *incidenceChanger READ incidenceChanger CONSTANT)
    Q_PROPERTY(UndoRedoData undoRedoData READ undoRedoData NOTIFY undoRedoDataChanged)

public:
    explicit CalendarManager(QObject *parent = nullptr);
    ~CalendarManager() override;

    KCheckableProxyModel *collectionSelectionProxyModel() const;
    void setCollectionSelectionProxyModel(KCheckableProxyModel *);

    [[nodiscard]] bool loading() const;
    QAbstractProxyModel *collections();
    QAbstractItemModel *todoCollections();
    QAbstractItemModel *viewCollections();
    [[nodiscard]] QList<qint64> enabledTodoCollections();
    void refreshEnabledTodoCollections();

    Q_INVOKABLE IncidenceWrapper *createIncidenceWrapper();

    Q_INVOKABLE void save();
    Akonadi::ETMCalendar::Ptr calendar() const;
    Akonadi::IncidenceChanger *incidenceChanger() const;
    Akonadi::CollectionFilterProxyModel *allCalendars();
    Q_INVOKABLE qint64 defaultCalendarId(IncidenceWrapper *incidenceWrapper);
    [[nodiscard]] UndoRedoData undoRedoData();

    Q_INVOKABLE Akonadi::Item incidenceItem(KCalendarCore::Incidence::Ptr incidence) const;
    Akonadi::Item incidenceItem(const QString &uid) const;
    KCalendarCore::Incidence::List childIncidences(const QString &uid) const;

    Q_INVOKABLE CalendarIncidenceJob *addIncidence(IncidenceWrapper *incidenceWrapper);
    Q_INVOKABLE CalendarIncidenceJob *editIncidence(IncidenceWrapper *incidenceWrapper);
    Q_INVOKABLE CalendarIncidenceJob *updateIncidenceDates(IncidenceWrapper *incidenceWrapper,
                                                           int startOffset,
                                                           int endOffset,
                                                           int occurrences = -1,
                                                           const Merkuro::KDateTime &occurrenceDate = Merkuro::KDateTime());
    Q_INVOKABLE bool hasChildren(KCalendarCore::Incidence::Ptr incidence);
    Q_INVOKABLE CalendarIncidenceJob *deleteIncidence(KCalendarCore::Incidence::Ptr incidence, bool deleteChildren = false);
    Q_INVOKABLE CalendarIncidenceJob *changeIncidenceCollection(KCalendarCore::Incidence::Ptr incidence, qint64 collectionId);
    Q_INVOKABLE bool canMoveIncidenceToCollection(KCalendarCore::Incidence::Ptr incidence, const Akonadi::Collection &collection);
    CalendarIncidenceJob *changeIncidenceCollection(Akonadi::Item item, qint64 collectionId);
    Q_INVOKABLE QVariantMap getCollectionDetails(QVariant collectionId);
    Q_INVOKABLE void setCollectionColor(qint64 collectionId, const QColor &color);
    Q_INVOKABLE QVariant getIncidenceSubclassed(KCalendarCore::Incidence::Ptr incidencePtr);
    Q_INVOKABLE void undoAction();
    Q_INVOKABLE void redoAction();
    Q_INVOKABLE Akonadi::Collection getCollection(qint64 collectionId);

    Q_INVOKABLE void updateAllCollections();
    Q_INVOKABLE void updateCollection(qint64 collectionId);
    Q_INVOKABLE void deleteCollection(qint64 collectionId);
    Q_INVOKABLE void toggleCollection(qint64 collectionId);

protected:
    virtual CalendarIncidenceJob *createIncidenceJob();

private Q_SLOTS:
    void delayedInit();

Q_SIGNALS:
    void loadingChanged();
    void calendarChanged();
    void undoRedoDataChanged();
    void enabledTodoCollectionsChanged();
    void updateIncidenceDatesFinished();
    void collectionColorsChanged();
    void incidenceAdded();
    void errorOccurred(const QString &errorOccurred);

private:
    CalendarIncidenceJob *startIncidenceJob(CalendarIncidenceJob *job);

    Akonadi::ETMCalendar::Ptr m_calendar = nullptr;
    Akonadi::IncidenceChanger *m_changer = nullptr;
    KDescendantsProxyModel *m_flatCollectionTreeModel = nullptr;
    ColorProxyModel *m_baseModel = nullptr;
    KCheckableProxyModel *m_selectionProxyModel = nullptr;
    Akonadi::ETMViewStateSaver *mCollectionSelectionModelStateSaver = nullptr;
    Akonadi::CollectionFilterProxyModel *m_allCalendars = nullptr;
    Akonadi::CollectionFilterProxyModel *m_eventMimeTypeFilterModel = nullptr;
    Akonadi::CollectionFilterProxyModel *m_todoMimeTypeFilterModel = nullptr;
    Akonadi::EntityRightsFilterModel *m_allCollectionsRightsFilterModel = nullptr;
    Akonadi::EntityRightsFilterModel *m_eventRightsFilterModel = nullptr;
    Akonadi::EntityRightsFilterModel *m_todoRightsFilterModel = nullptr;
    Akonadi::CollectionFilterProxyModel *m_todoViewCollectionModel = nullptr;
    Akonadi::CollectionFilterProxyModel *m_viewCollectionModel = nullptr;
    QList<qint64> m_enabledTodoCollections;
    KConfigWatcher::Ptr m_colorWatcher;
    Akonadi::SearchCollectionHelper mSearchCollectionHelper;
    CalendarConfig *m_config = nullptr;
};

Q_DECLARE_METATYPE(Akonadi::ETMCalendar::Ptr)
