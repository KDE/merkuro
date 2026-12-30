// SPDX-FileCopyrightText: 2021 Claudio Cambra <claudio.cambra@gmail.com>
// SPDX-License-Identifier: LGPL-2.0-or-later

#include "models/incidenceoccurrencemodel.h"
#include "models/hourlyincidencemodel.h"

#include "filter.h"
#include "utils.h"
#include <Akonadi/CollectionColorAttribute>
#include <Akonadi/CollectionCreateJob>
#include <Akonadi/CollectionFetchJob>
#include <Akonadi/CollectionModifyJob>
#include <Akonadi/IncidenceChanger>
#include <Akonadi/ItemCreateJob>
#include <KCalendarCore/Event>
#include <KCalendarCore/Incidence>
#include <KCalendarCore/Todo>
#include <KCheckableProxyModel>
#include <KFormat>
#include <QAbstractItemModelTester>
#include <QSignalSpy>
#include <QTest>
#include <QTimeZone>
#include <akonadi/qtest_akonadi.h>
using namespace Qt::Literals::StringLiterals;
class IncidenceOccurrenceModelTest : public QObject
{
    Q_OBJECT

public:
    IncidenceOccurrenceModelTest() = default;
    ~IncidenceOccurrenceModelTest() override = default;

    bool standardSetupModel(IncidenceOccurrenceModel &model)
    {
        QSignalSpy loadingChanged(&model, &IncidenceOccurrenceModel::loadingChanged);

        model.setStart(Merkuro::KDateTime(m_now));
        model.setLength(m_testModelLength);
        model.setCalendar(m_calendar);

        return loadingChanged.wait(3000) && !model.loading() && model.rowCount() == m_expectedIncidenceCount;
    }

    bool addTestTodo(const IncidenceOccurrenceModel &model)
    {
        const auto modelRowCount = model.rowCount();

        QSignalSpy loadingChanged(&model, &IncidenceOccurrenceModel::loadingChanged);
        QSignalSpy createFinished(m_calendar->incidenceChanger(), &Akonadi::IncidenceChanger::createFinished);

        const auto createResult = m_calendar->incidenceChanger()->createIncidence(m_testTodo, m_testCollection);

        return createResult != -1 && createFinished.wait(3000) && loadingChanged.wait(3000) && !model.loading() && model.rowCount() == modelRowCount + 1;
    }

public Q_SLOTS:
    void checkAllItems(KCheckableProxyModel *model, const QModelIndex &parent = QModelIndex())
    {
        const int rowCount = model->rowCount(parent);
        for (int row = 0; row < rowCount; ++row) {
            QModelIndex index = model->index(row, 0, parent);
            model->setData(index, Qt::Checked, Qt::CheckStateRole);

            if (model->rowCount(index) > 0) {
                checkAllItems(model, index);
            }
        }
    }

    void resetCalendar()
    {
        QSignalSpy deleteFinished(m_calendar.data(), &Akonadi::ETMCalendar::deleteFinished);

        if (const auto todoExists = m_calendar->todo(m_testTodo->uid())) {
            m_calendar->deleteIncidence(m_testTodo);
            deleteFinished.wait(2000);
        }
    }

    Akonadi::Collection createKnutCollection(const QString &name, Akonadi::Collection::Rights rights)
    {
        auto fetch = new Akonadi::CollectionFetchJob(Akonadi::Collection::root(), Akonadi::CollectionFetchJob::Recursive, this);
        if (!fetch->exec()) {
            return {};
        }
        Akonadi::Collection root;
        for (const auto &collection : fetch->collections()) {
            if (collection.resource().startsWith("akonadi_knut_resource"_L1) && collection.parentCollection() == Akonadi::Collection::root()) {
                root = collection;
                break;
            }
        }
        if (!root.isValid()) {
            return {};
        }

        Akonadi::Collection proposed;
        proposed.setParentCollection(root);
        proposed.setName(name);
        proposed.setContentMimeTypes({KCalendarCore::Event::eventMimeType()});
        proposed.setRights(rights);
        auto create = new Akonadi::CollectionCreateJob(proposed, this);
        if (!create->exec()) {
            return {};
        }
        return create->collection();
    }

    // uid is unique per copy; copies of one event share schedulingId
    bool createEvent(const Akonadi::Collection &collection, const QString &uid, const QString &summary, const QString &schedulingId)
    {
        KCalendarCore::Event::Ptr event(new KCalendarCore::Event);
        event->setSchedulingID(schedulingId, uid);
        event->setSummary(summary);
        event->setDtStart(m_now.addDays(2).addSecs(10 * 3600));
        event->setDtEnd(m_now.addDays(2).addSecs(11 * 3600));

        Akonadi::Item item;
        item.setMimeType(event->mimeType());
        item.setPayload<KCalendarCore::Incidence::Ptr>(event);
        auto create = new Akonadi::ItemCreateJob(item, collection, this);
        return create->exec();
    }

private:
    // uid is unique per copy; copies of one event share schedulingId
    static IncidenceOccurrenceModel::Occurrence
    copyOf(const QString &uid, const QString &schedulingId, qint64 collectionId, const QColor &color = Qt::blue, int startHour = 10, int endHour = 11)
    {
        auto incidence = KCalendarCore::Event::Ptr::create();
        incidence->setSchedulingID(schedulingId, uid);
        incidence->setSummary(u"Meeting"_s);
        const QDate day(2040, 1, 5);
        return {.start = QDateTime(day, QTime(startHour, 0)),
                .end = QDateTime(day, QTime(endHour, 0)),
                .incidence = incidence,
                .color = color,
                .collectionId = collectionId,
                .allDay = false,
                .collectionIds = {collectionId},
                .calendarColor = color};
    }

    static IncidenceOccurrenceModel::Occurrence allDayCopyOf(const QString &uid, qint64 collectionId, const QDate &day, const QTimeZone &zone)
    {
        auto occurrence = copyOf(uid, u"holiday"_s, collectionId);
        occurrence.allDay = true;
        occurrence.start = QDateTime(day, QTime(0, 0), zone);
        occurrence.end = QDateTime(day, QTime(0, 0), zone);
        return occurrence;
    }

    static QStringList uids(const QList<IncidenceOccurrenceModel::Occurrence> &occurrences)
    {
        QStringList result;
        for (const auto &occurrence : occurrences) {
            result.append(occurrence.incidence->uid());
        }
        return result;
    }

    Akonadi::ETMCalendar::Ptr m_calendar;
    KCalendarCore::Todo::Ptr m_testTodo;
    Akonadi::Collection m_testCollection;
    Filter m_testFilter;

    const QString m_testTag = u"Tag 2"_s;
    const QDateTime m_now = QDate(2022, 01, 10).startOfDay();
    static constexpr auto m_testModelLength = 7;

    // Our test calendar file has an event that recurs every day.
    // This event is an all-day event that covers two full days.
    //
    // That means we will always have one more occurrence than the model length
    // as we will get overlap from the occurrence that starts a day before the
    // model's start date and ends on the day the model starts.
    static constexpr auto m_expectedIncidenceCount = m_testModelLength + 1;

private Q_SLOTS:
    void initTestCase()
    {
        AkonadiTest::checkTestIsIsolated();

        m_calendar.reset(new Akonadi::ETMCalendar);
        QSignalSpy collectionsAdded(m_calendar.data(), &Akonadi::ETMCalendar::collectionsAdded);
        QVERIFY(collectionsAdded.wait(10000));

        QSignalSpy calendarChanged(m_calendar.data(), &Akonadi::ETMCalendar::calendarChanged);
        QVERIFY(calendarChanged.wait(10000));
        checkAllItems(m_calendar->checkableProxyModel());

        QVERIFY(!m_calendar->isLoading());
        QVERIFY(!m_calendar->items().isEmpty());

        // Grab the collection we are using for testing
        const auto firstCollectionAddedEmitted = collectionsAdded.first();
        const auto collectionsList = firstCollectionAddedEmitted.first().value<Akonadi::Collection::List>();
        m_testCollection = collectionsList.first();
        QVERIFY(m_testCollection.isValid());

        m_testTodo.reset(new KCalendarCore::Todo);
        m_testTodo->setSummary(u"Test todo"_s);
        m_testTodo->setCompleted(true);
        m_testTodo->setDtStart(m_now.addDays(1));
        m_testTodo->setDtDue(m_now.addDays(1));
        m_testTodo->setPriority(1);
        m_testTodo->setCategories(m_testTag);
        m_testTodo->setUid(u"__test_todo__"_s);

        m_testFilter.setTags({m_testTag});
    }

    void testModelSettableProperties()
    {
        resetCalendar();

        IncidenceOccurrenceModel model;
        QSignalSpy startChanged(&model, &IncidenceOccurrenceModel::startChanged);
        QSignalSpy lengthChanged(&model, &IncidenceOccurrenceModel::lengthChanged);
        QSignalSpy calendarChanged(&model, &IncidenceOccurrenceModel::calendarChanged);
        QSignalSpy filterChanged(&model, &IncidenceOccurrenceModel::filterChanged);
        QSignalSpy resetThrottleIntervalChanged(&model, &IncidenceOccurrenceModel::resetThrottleIntervalChanged);
        static constexpr auto testRefreshIntervalThrottle = 200;

        model.setStart(Merkuro::KDateTime(m_now));
        QCOMPARE(model.start(), Merkuro::KDateTime(m_now));
        QCOMPARE(startChanged.count(), 1);

        model.setLength(m_testModelLength);
        QCOMPARE(model.length(), m_testModelLength);
        QCOMPARE(lengthChanged.count(), 1);

        model.setCalendar(m_calendar);
        QCOMPARE(model.calendar(), m_calendar);
        QCOMPARE(calendarChanged.count(), 1);

        model.setFilter(&m_testFilter);
        QCOMPARE(model.filter(), &m_testFilter);
        QCOMPARE(filterChanged.count(), 1);

        model.setResetThrottleInterval(testRefreshIntervalThrottle);
        QCOMPARE(model.resetThrottleInterval(), testRefreshIntervalThrottle);
        QCOMPARE(resetThrottleIntervalChanged.count(), 1);
    }

    void testLoadingSignalling()
    {
        resetCalendar();

        IncidenceOccurrenceModel model;
        QAbstractItemModelTester modelTester(&model);

        QSignalSpy loadingChanged(&model, &IncidenceOccurrenceModel::loadingChanged);

        // Setting each of these props triggers a reset to be scheduled,
        // but until a calendar is set nothing should happen. Let's check.
        // Wait for at least the time it takes for the throttler to let a reset happen
        const auto signalWaitTime = model.resetThrottleInterval() + 1; // To be safe
        model.setStart(Merkuro::KDateTime(m_now));
        model.setLength(m_testModelLength);
        QVERIFY(!loadingChanged.wait(signalWaitTime));
        QCOMPARE(loadingChanged.count(), 0);
        QVERIFY(!model.loading());

        // We now set the calendar so we expect loading state to change.
        // The model does not do things asynchronously, so by the time we
        // get a signal both the loading start and the loading end change
        // signals have been emitted
        model.setCalendar(m_calendar);
        QVERIFY(loadingChanged.wait(signalWaitTime + 3000));
        QCOMPARE(loadingChanged.count(), 2);
        QVERIFY(!model.loading());
    }

    void testAddCalendar()
    {
        resetCalendar();

        IncidenceOccurrenceModel model;
        QAbstractItemModelTester modelTester(&model);
        QSignalSpy loadingChanged(&model, &IncidenceOccurrenceModel::loadingChanged);

        model.setStart(Merkuro::KDateTime(m_now));
        model.setLength(m_testModelLength);
        model.setCalendar(m_calendar);

        // Don't use standardSetupModel -- let's see where exactly things go wrong
        QVERIFY(loadingChanged.wait(3000));
        QCOMPARE(loadingChanged.count(), 2);
        QVERIFY(!model.loading());

        QCOMPARE(model.rowCount(), m_expectedIncidenceCount);
    }

    void testUnchangedRefreshKeepsRows()
    {
        IncidenceOccurrenceModel model;
        QVERIFY(standardSetupModel(model));
        QSignalSpy modelReset(&model, &QAbstractItemModel::modelReset);
        QSignalSpy dataChanged(&model, &QAbstractItemModel::dataChanged);
        QSignalSpy rowsInserted(&model, &QAbstractItemModel::rowsInserted);
        QSignalSpy rowsRemoved(&model, &QAbstractItemModel::rowsRemoved);
        QSignalSpy loadingChanged(&model, &IncidenceOccurrenceModel::loadingChanged);
        Filter filter;
        model.setFilter(&filter);
        QVERIFY(loadingChanged.wait(3000));
        QCOMPARE(modelReset.count(), 0);
        QCOMPARE(dataChanged.count(), 0);
        QCOMPARE(rowsInserted.count(), 0);
        QCOMPARE(rowsRemoved.count(), 0);
    }

    void testChangingStartClearsOccurrences()
    {
        IncidenceOccurrenceModel model;
        QVERIFY(standardSetupModel(model));
        QVERIFY(model.rowCount() > 0);

        // Far enough that no occurrence of the old range reaches into the new one
        model.setStart(Merkuro::KDateTime(m_now.addDays(m_testModelLength * 2)));
        QCOMPARE(model.rowCount(), 0);
    }

    void testExtendingRangeKeepsOccurrences()
    {
        IncidenceOccurrenceModel model;
        QVERIFY(standardSetupModel(model));
        QSignalSpy modelReset(&model, &QAbstractItemModel::modelReset);

        model.setLength(m_testModelLength * 2);
        QCOMPARE(model.rowCount(), m_expectedIncidenceCount);
        QCOMPARE(modelReset.count(), 0);

        // The reload adds the new days
        QTRY_COMPARE(model.rowCount(), m_testModelLength * 2 + 1);
        QCOMPARE(modelReset.count(), 0);
    }

    void testMovingStartKeepsOccurrencesInRange()
    {
        IncidenceOccurrenceModel model;
        QVERIFY(standardSetupModel(model));

        const auto newStart = m_now.addDays(3);
        QSignalSpy modelReset(&model, &QAbstractItemModel::modelReset);
        const QPersistentModelIndex retained(model.index(model.rowCount() - 1, 0));
        model.setStart(Merkuro::KDateTime(newStart));
        QCOMPARE(modelReset.count(), 0);
        QVERIFY(retained.isValid());

        // The third day's occurrence lasts two days and reaches into the new first one
        QCOMPARE(model.rowCount(), m_testModelLength - 1);
        for (int row = 0; row < model.rowCount(); ++row) {
            const auto end = model.index(row, 0).data(IncidenceOccurrenceModel::EndTime).value<Merkuro::KDateTime>().dateTime();
            QVERIFY2(end >= newStart, qPrintable(end.toString(Qt::ISODate)));
        }
    }

    void testOverlapsRange_data()
    {
        QTest::addColumn<QDateTime>("start");
        QTest::addColumn<QDateTime>("end");
        QTest::addColumn<bool>("allDay");
        QTest::addColumn<bool>("overlaps");

        const auto at = [](int day, int hour) {
            return QDateTime(QDate(2040, 1, day), QTime(hour, 0));
        };
        // Range: 10 January 00:00 to 17 January 12:59:59
        QTest::newRow("starts in the range") << at(12, 10) << at(12, 11) << false << true;
        QTest::newRow("starts with the range, no duration") << at(10, 0) << at(10, 0) << false << true;
        QTest::newRow("starts after the range") << at(17, 13) << at(17, 14) << false << false;
        QTest::newRow("ends before the range") << at(9, 10) << at(9, 11) << false << false;
        QTest::newRow("ends when the range starts") << at(9, 22) << at(10, 0) << false << false;
        QTest::newRow("ends in the range") << at(9, 22) << at(10, 1) << false << true;
        QTest::newRow("all day, last day is the first of the range") << at(9, 0) << at(10, 0) << true << true;
        QTest::newRow("all day, last day is before the range") << at(8, 0) << at(9, 0) << true << false;
        QTest::newRow("started before the range, no end") << at(9, 10) << QDateTime() << false << false;
    }

    void testOverlapsRange()
    {
        QFETCH(QDateTime, start);
        QFETCH(QDateTime, end);
        QFETCH(bool, allDay);
        QFETCH(bool, overlaps);

        const IncidenceOccurrenceModel::Occurrence occurrence{.start = start, .end = end, .incidence = {}, .color = {}, .collectionId = 1, .allDay = allDay};
        const QDateTime rangeStart(QDate(2040, 1, 10), QTime(0, 0));
        const QDateTime rangeEnd(QDate(2040, 1, 17), QTime(12, 59, 59));
        QCOMPARE(IncidenceOccurrenceModel::overlapsRange(occurrence, rangeStart, rangeEnd), overlaps);
    }

    void testData()
    {
        resetCalendar();

        IncidenceOccurrenceModel model;
        QAbstractItemModelTester modelTester(&model);
        QVERIFY(standardSetupModel(model));
        QCOMPARE(model.rowCount(), m_expectedIncidenceCount);

        // Test that the data function gives us the event info we have in our calendar file
        const auto index = model.index(0, 0);
        QCOMPARE(index.data(IncidenceOccurrenceModel::Summary).toString(), u"Test event"_s);
        QCOMPARE(index.data(IncidenceOccurrenceModel::Description).toString(), u"Big testing description"_s);
        QCOMPARE(index.data(IncidenceOccurrenceModel::Location).toString(), u"Testing land"_s);

        // It's an all day event
        QDateTime eventStartTimeToday(m_now.date().startOfDay());
        QCOMPARE(index.data(IncidenceOccurrenceModel::StartTime).value<Merkuro::KDateTime>().dateTime().toMSecsSinceEpoch(),
                 eventStartTimeToday.toMSecsSinceEpoch());
        QCOMPARE(index.data(IncidenceOccurrenceModel::EndTime).value<Merkuro::KDateTime>().dateTime().toMSecsSinceEpoch(),
                 eventStartTimeToday.addDays(1).toMSecsSinceEpoch());

        const auto duration = index.data(IncidenceOccurrenceModel::Duration).value<KCalendarCore::Duration>();
        QCOMPARE(duration.asDays(), 1);
        KFormat format;
        QCOMPARE(index.data(IncidenceOccurrenceModel::DurationString).toString(), CalendarUtils::formatSpelloutDuration(duration, format, true));

        QVERIFY(index.data(IncidenceOccurrenceModel::Recurs).toBool());
        QVERIFY(index.data(IncidenceOccurrenceModel::HasReminders).toBool());
        QCOMPARE(index.data(IncidenceOccurrenceModel::Priority).toInt(), 0);
        QVERIFY(index.data(IncidenceOccurrenceModel::AllDay).toBool());

        // CalendarManager generates the colors for different collections so let's skip that check, since it will give invalid

        QVERIFY(index.data(IncidenceOccurrenceModel::CollectionId).canConvert<Akonadi::Collection::Id>());

        QVERIFY(!index.data(IncidenceOccurrenceModel::TodoCompleted).toBool()); // An event should always return false for this
        QVERIFY(!index.data(IncidenceOccurrenceModel::IsOverdue).toBool());
        QVERIFY(!index.data(IncidenceOccurrenceModel::IsReadOnly).toBool());

        QVERIFY(!index.data(IncidenceOccurrenceModel::IncidenceId).toString().isNull());
        QCOMPARE(index.data(IncidenceOccurrenceModel::IncidenceType).toInt(), KCalendarCore::Incidence::TypeEvent);
        QCOMPARE(index.data(IncidenceOccurrenceModel::IncidenceTypeStr).toString(), u"Event"_s);

        QVERIFY(index.data(IncidenceOccurrenceModel::IncidencePtr).canConvert<KCalendarCore::Incidence::Ptr>());
        QVERIFY(index.data(IncidenceOccurrenceModel::IncidenceOccurrence).canConvert<IncidenceOccurrenceModel::Occurrence>());
    }

    void testIncidenceAdded()
    {
        resetCalendar();

        IncidenceOccurrenceModel model;
        QAbstractItemModelTester modelTester(&model);
        QVERIFY(standardSetupModel(model));
        QCOMPARE(model.rowCount(), m_expectedIncidenceCount);

        // Let's not use the addTestTodo helper so we get information on where exactly things broke
        // We want to make sure that we get both the final loadingChanged signal as well as the model's
        // row inserted signal.
        QSignalSpy createFinished(m_calendar->incidenceChanger(), &Akonadi::IncidenceChanger::createFinished);
        QSignalSpy loadingChanged(&model, &IncidenceOccurrenceModel::loadingChanged);
        QSignalSpy modelReset(&model, &IncidenceOccurrenceModel::modelReset);
        QSignalSpy rowsInserted(&model, &QAbstractItemModel::rowsInserted);
        const QPersistentModelIndex existing(model.index(0, 0));

        QVERIFY(m_calendar->incidenceChanger()->createIncidence(m_testTodo, m_testCollection) != -1);
        QVERIFY(createFinished.wait(5000));

        QVERIFY(loadingChanged.wait(3000));
        QVERIFY(!model.loading());

        QCOMPARE(modelReset.count(), 0);
        QCOMPARE(rowsInserted.count(), 1);
        QVERIFY(existing.isValid());
        QCOMPARE(model.rowCount(), m_expectedIncidenceCount + 1);
    }

    void testIncidenceRemoved()
    {
        resetCalendar();

        IncidenceOccurrenceModel model;
        QAbstractItemModelTester modelTester(&model);
        QVERIFY(standardSetupModel(model));
        QCOMPARE(model.rowCount(), m_expectedIncidenceCount);

        // First add the test todo...
        QVERIFY(addTestTodo(model));

        // Then remove it and verify the incidence occurrence model reflects the change
        QSignalSpy deleteFinished(m_calendar.data(), &Akonadi::ETMCalendar::deleteFinished);
        QSignalSpy loadingChanged(&model, &IncidenceOccurrenceModel::loadingChanged);
        QSignalSpy modelReset(&model, &QAbstractItemModel::modelReset);
        QSignalSpy rowsRemoved(&model, &QAbstractItemModel::rowsRemoved);

        resetCalendar();

        QVERIFY(loadingChanged.wait(3000));
        QTRY_COMPARE(model.rowCount(), m_expectedIncidenceCount);
        QVERIFY(!model.loading());
        QCOMPARE(modelReset.count(), 0);
        QCOMPARE(rowsRemoved.count(), 1);
    }

    void testIncidenceDataChanged()
    {
        resetCalendar();

        IncidenceOccurrenceModel model;
        QAbstractItemModelTester modelTester(&model);
        QVERIFY(standardSetupModel(model));
        QCOMPARE(model.rowCount(), m_expectedIncidenceCount);

        // First add the test todo...
        QVERIFY(addTestTodo(model));

        // Now let's create a copy and modify it
        const KCalendarCore::Todo::Ptr todoClone(m_testTodo->clone());
        const auto newSummary = u"New summary!"_s;
        todoClone->setSummary(newSummary);

        // Then try modifying it
        QSignalSpy modifyFinished(m_calendar.data(), &Akonadi::ETMCalendar::modifyFinished);
        QSignalSpy loadingChanged(&model, &IncidenceOccurrenceModel::loadingChanged);
        QSignalSpy modelReset(&model, &IncidenceOccurrenceModel::modelReset);
        QSignalSpy dataChanged(&model, &QAbstractItemModel::dataChanged);
        const auto matches = model.match(model.index(0, 0), IncidenceOccurrenceModel::IncidenceId, m_testTodo->uid(), 1, Qt::MatchExactly);
        QCOMPARE(matches.size(), 1);
        const QPersistentModelIndex todo(matches.first());
        HourlyIncidenceModel hourly;
        hourly.setModel(&model);
        QSignalSpy daysChanged(&hourly, &QAbstractItemModel::dataChanged);

        m_calendar->modifyIncidence(todoClone);
        QVERIFY(modifyFinished.wait(3000));

        QVERIFY(loadingChanged.wait(3000));
        QVERIFY(!model.loading());

        QCOMPARE(modelReset.count(), 0);
        QCOMPARE(dataChanged.count(), 1);
        QCOMPARE(dataChanged.first().first().toModelIndex(), QModelIndex(todo));
        QCOMPARE(todo.data(IncidenceOccurrenceModel::Summary).toString(), newSummary);
        QCOMPARE(daysChanged.count(), 1);
        QCOMPARE(daysChanged.first().at(0).toModelIndex().row(), 1);
        QCOMPARE(daysChanged.first().at(1).toModelIndex().row(), 1);
        QCOMPARE(model.rowCount(), m_expectedIncidenceCount + 1);
    }

    void testCollectionChanged()
    {
        resetCalendar();

        IncidenceOccurrenceModel model;
        QAbstractItemModelTester modelTester(&model);
        QVERIFY(standardSetupModel(model));
        const QPersistentModelIndex first(model.index(0, 0));
        QVERIFY(!first.data(IncidenceOccurrenceModel::IsReadOnly).toBool());

        const auto original = m_calendar->collection(first.data(IncidenceOccurrenceModel::CollectionId).toLongLong());
        QVERIFY(original.isValid());
        const auto originalColor = first.data(IncidenceOccurrenceModel::Color).value<QColor>();
        const QColor newColor(0x12, 0x34, 0x56);
        QVERIFY(originalColor != newColor);

        QSignalSpy modelReset(&model, &QAbstractItemModel::modelReset);
        QSignalSpy dataChanged(&model, &QAbstractItemModel::dataChanged);

        auto changed = original;
        changed.setRights(Akonadi::Collection::ReadOnly);
        changed.attribute<Akonadi::CollectionColorAttribute>(Akonadi::Collection::AddIfMissing)->setColor(newColor);
        auto modifyJob = new Akonadi::CollectionModifyJob(changed, this);
        AKVERIFYEXEC(modifyJob);
        QTRY_COMPARE(first.data(IncidenceOccurrenceModel::Color).value<QColor>(), newColor);
        QTRY_VERIFY(first.data(IncidenceOccurrenceModel::IsReadOnly).toBool());
        QVERIFY(dataChanged.count() > 0);
        QCOMPARE(modelReset.count(), 0);

        // The other tests share this collection
        auto restored = changed;
        restored.setRights(original.rights());
        restored.attribute<Akonadi::CollectionColorAttribute>()->setColor(originalColor);
        auto restoreJob = new Akonadi::CollectionModifyJob(restored, this);
        AKVERIFYEXEC(restoreJob);
        QTRY_VERIFY(!first.data(IncidenceOccurrenceModel::IsReadOnly).toBool());
        QTRY_COMPARE(first.data(IncidenceOccurrenceModel::Color).value<QColor>(), originalColor);
    }

    void testTodoData()
    {
        resetCalendar();

        IncidenceOccurrenceModel model;
        QAbstractItemModelTester modelTester(&model);
        QVERIFY(standardSetupModel(model));
        QCOMPARE(model.rowCount(), m_expectedIncidenceCount);

        QVERIFY(addTestTodo(model));

        const auto todoIndex = model.index(model.rowCount() - 1, 0);
        QVERIFY(todoIndex.data(IncidenceOccurrenceModel::TodoCompleted).toBool());

        QCOMPARE(todoIndex.data(IncidenceOccurrenceModel::EndTime).value<Merkuro::KDateTime>().dateTime(), m_testTodo->dtDue());
        // Completed, so not overdue whatever its due date
        QVERIFY(!todoIndex.data(IncidenceOccurrenceModel::IsOverdue).toBool());
        QCOMPARE(todoIndex.data(IncidenceOccurrenceModel::Priority).toInt(), 1);
    }

    void testFiltering()
    {
        resetCalendar();

        IncidenceOccurrenceModel model;
        QAbstractItemModelTester modelTester(&model);
        QVERIFY(standardSetupModel(model));
        QCOMPARE(model.rowCount(), m_expectedIncidenceCount);

        QVERIFY(addTestTodo(model));

        QSignalSpy loadingChanged(&model, &IncidenceOccurrenceModel::loadingChanged);
        model.setFilter(&m_testFilter);
        QCOMPARE(model.filter(), &m_testFilter);
        QVERIFY(loadingChanged.wait(3000));
        QVERIFY(!model.loading());

        QCOMPARE(model.rowCount(), 1);

        model.setFilter({});
        QVERIFY(loadingChanged.wait(3000));
        QVERIFY(!model.loading());
        QCOMPARE(model.rowCount(), m_expectedIncidenceCount + 1);
    }

    void testMergeCopiesFromDifferentCalendars()
    {
        // Lowest id but read-only: a writable copy must still win
        const auto readOnly = copyOf(u"ro"_s, u"shared"_s, 5, Qt::red);
        // Last: a read-only incidence ignores changes
        readOnly.incidence->setReadOnly(true);

        const QList<IncidenceOccurrenceModel::Occurrence> input{
            copyOf(u"before"_s, u"before"_s, 10),
            readOnly,
            copyOf(u"w20"_s, u"shared"_s, 20, Qt::green),
            copyOf(u"middle"_s, u"middle"_s, 10, Qt::blue, 12, 13),
            copyOf(u"w10"_s, u"shared"_s, 10, Qt::yellow),
        };

        const auto merged = IncidenceOccurrenceModel::mergeOccurrences(input);

        // The merged row stays where its earliest copy was
        QCOMPARE(uids(merged), (QStringList{u"before"_s, u"w10"_s, u"middle"_s}));
        const auto &shared = merged.at(1);
        QCOMPARE(shared.collectionId, 10);
        QCOMPARE(shared.collectionIds, (QList<qint64>{10, 20, 5}));
        QCOMPARE(shared.color, QColor(Qt::yellow));
        QCOMPARE(shared.calendarColors, (QList<QColor>{Qt::yellow, Qt::green, Qt::red}));

        QCOMPARE(merged.at(0).collectionIds, (QList<qint64>{10}));
        QVERIFY(merged.at(0).calendarColors.isEmpty());
    }

    void testMergeSameContent_data()
    {
        QTest::addColumn<QString>("titleA");
        QTest::addColumn<QString>("titleB");
        QTest::addColumn<int>("startHour");
        QTest::addColumn<int>("endHour");
        QTest::addColumn<qint64>("collectionId");
        QTest::addColumn<int>("rows");

        const auto title = u"Team lunch"_s;
        QTest::newRow("same title and times") << title << title << 10 << 11 << qint64{20} << 1;
        QTest::newRow("case and spaces") << title << u" team  Lunch"_s << 10 << 11 << qint64{20} << 1;
        QTest::newRow("other title") << title << u"Team dinner"_s << 10 << 11 << qint64{20} << 2;
        QTest::newRow("no title") << QString() << QString() << 10 << 11 << qint64{20} << 2;
        QTest::newRow("other start") << title << title << 9 << 11 << qint64{20} << 2;
        QTest::newRow("other end") << title << title << 10 << 12 << qint64{20} << 2;
        QTest::newRow("same calendar") << title << title << 10 << 11 << qint64{10} << 2;
    }

    void testMergeSameContent()
    {
        QFETCH(const QString, titleA);
        QFETCH(const QString, titleB);
        QFETCH(const int, startHour);
        QFETCH(const int, endHour);
        QFETCH(const qint64, collectionId);
        QFETCH(const int, rows);

        const auto a = copyOf(u"a"_s, u"a"_s, 10);
        a.incidence->setSummary(titleA);
        const auto b = copyOf(u"b"_s, u"b"_s, collectionId, Qt::blue, startHour, endHour);
        b.incidence->setSummary(titleB);
        QCOMPARE(IncidenceOccurrenceModel::mergeOccurrences({a, b}).size(), rows);
        QCOMPARE(IncidenceOccurrenceModel::mergeOccurrences({b, a}).size(), rows);
    }

    void testMergeComparesAttendees_data()
    {
        QTest::addColumn<QStringList>("attendees");
        QTest::addColumn<QString>("organizer");
        QTest::addColumn<int>("rows");

        QTest::newRow("none") << QStringList{} << QString() << 1;
        QTest::newRow("none but an organizer") << QStringList{} << u"eve@example.org"_s << 1;
        QTest::newRow("no address") << QStringList{QString()} << u"eve@example.org"_s << 1;
        QTest::newRow("some in common") << QStringList{u"Bob@example.org"_s, u"eve@example.org"_s} << QString() << 1;
        QTest::newRow("organizer in common") << QStringList{u"eve@example.org"_s} << u"bob@example.org"_s << 1;
        QTest::newRow("nobody in common") << QStringList{u"eve@example.org"_s} << QString() << 2;
    }

    void testMergeComparesAttendees()
    {
        QFETCH(const QStringList, attendees);
        QFETCH(const QString, organizer);
        QFETCH(const int, rows);

        const auto a = copyOf(u"a"_s, u"a"_s, 10);
        a.incidence->addAttendee(KCalendarCore::Attendee(QString(), u"alice@example.org"_s));
        a.incidence->addAttendee(KCalendarCore::Attendee(QString(), u"bob@example.org"_s));
        const auto b = copyOf(u"b"_s, u"b"_s, 20);
        for (const auto &email : attendees) {
            // Named, as an attendee without name and address is not kept
            b.incidence->addAttendee(KCalendarCore::Attendee(u"Name"_s, email));
        }
        QCOMPARE(b.incidence->attendees().size(), attendees.size());
        b.incidence->setOrganizer(KCalendarCore::Person(QString(), organizer));
        QCOMPARE(IncidenceOccurrenceModel::mergeOccurrences({a, b}).size(), rows);
        QCOMPARE(IncidenceOccurrenceModel::mergeOccurrences({b, a}).size(), rows);
    }

    void testMergePrefersSchedulingIdOverContent()
    {
        // The lookalike comes first, but the copy of the invitation is the better match
        const QList<IncidenceOccurrenceModel::Occurrence> input{
            copyOf(u"lookalike"_s, u"other"_s, 10),
            copyOf(u"copy 20"_s, u"shared"_s, 20),
            copyOf(u"copy 10"_s, u"shared"_s, 10),
        };
        const auto merged = IncidenceOccurrenceModel::mergeOccurrences(input);
        QCOMPARE(uids(merged), (QStringList{u"lookalike"_s, u"copy 10"_s}));
        QCOMPARE(merged.at(1).collectionIds, (QList<qint64>{10, 20}));
    }

    void testMergeComparesTitleOfMainCopy()
    {
        // The copy in calendar 20 still has the old title, which another event has too
        const auto main = copyOf(u"main"_s, u"shared"_s, 10);
        main.incidence->setSummary(u"New title"_s);
        const auto outdated = copyOf(u"outdated"_s, u"shared"_s, 20);
        const auto other = copyOf(u"other"_s, u"other"_s, 30);
        QCOMPARE(uids(IncidenceOccurrenceModel::mergeOccurrences({main, outdated, other})), (QStringList{u"main"_s, u"other"_s}));
        QCOMPARE(uids(IncidenceOccurrenceModel::mergeOccurrences({outdated, main, other})), (QStringList{u"main"_s, u"other"_s}));
    }

    void testMergeKeepsMovedOccurrenceApart()
    {
        // Calendar 10 moved Monday's occurrence onto Tuesday's slot and has no Tuesday
        const QDateTime monday(QDate(2040, 1, 2), QTime(10, 0));
        const QDateTime tuesday(QDate(2040, 1, 3), QTime(10, 0));
        auto moved = copyOf(u"moved"_s, u"weekly"_s, 10);
        moved.recurrenceId = monday;
        auto regular = copyOf(u"regular"_s, u"weekly"_s, 20);
        regular.recurrenceId = tuesday;
        QCOMPARE(IncidenceOccurrenceModel::mergeOccurrences({moved, regular}).size(), 2);
    }

    void testMergeKeepsOtherOccurrencesApart()
    {
        // Other occurrences of a recurring event
        const QList<IncidenceOccurrenceModel::Occurrence> input{copyOf(u"a"_s, u"shared"_s, 10), copyOf(u"b"_s, u"shared"_s, 20, Qt::blue, 9, 11)};
        QCOMPARE(IncidenceOccurrenceModel::mergeOccurrences(input).size(), 2);
    }

    void testMergePairsSameOccurrenceOfSeries()
    {
        // Calendar 10 moved Monday's occurrence onto Tuesday's slot: not a copy of Tuesday
        const QDateTime monday(QDate(2040, 1, 2), QTime(10, 0));
        const QDateTime tuesday(QDate(2040, 1, 3), QTime(10, 0));
        const auto occurrenceOf = [&tuesday](const QString &label, qint64 collectionId, const QDateTime &recurrenceId) {
            auto occurrence = copyOf(label, u"weekly"_s, collectionId);
            occurrence.start = tuesday;
            occurrence.end = tuesday.addSecs(3600);
            occurrence.recurrenceId = recurrenceId;
            return occurrence;
        };
        const QList<IncidenceOccurrenceModel::Occurrence> input{
            occurrenceOf(u"moved monday 10"_s, 10, monday),
            occurrenceOf(u"tuesday 10"_s, 10, tuesday),
            occurrenceOf(u"tuesday 20"_s, 20, tuesday),
        };

        const auto merged = IncidenceOccurrenceModel::mergeOccurrences(input);
        QCOMPARE(uids(merged), (QStringList{u"moved monday 10"_s, u"tuesday 10"_s}));
        QCOMPARE(merged.at(0).collectionIds, (QList<qint64>{10}));
        QCOMPARE(merged.at(1).collectionIds, (QList<qint64>{10, 20}));
    }

    void testMergeSegmentsUseCalendarColors()
    {
        // Segments use the calendar colors, not the event color
        auto a = copyOf(u"a"_s, u"shared"_s, 10, Qt::green);
        a.calendarColor = Qt::red;
        auto b = copyOf(u"b"_s, u"shared"_s, 20, Qt::green);
        b.calendarColor = Qt::blue;
        // A calendar without a color: gray
        auto c = copyOf(u"c"_s, u"shared"_s, 30, QColor());
        const auto merged = IncidenceOccurrenceModel::mergeOccurrences({a, b, c});
        QCOMPARE(merged.size(), 1);
        QCOMPARE(merged.first().color, QColor(Qt::green));
        QCOMPARE(merged.first().calendarColors, (QList<QColor>{Qt::red, Qt::blue, Qt::gray}));
    }

    void testMergeNeverWithinOneCalendar()
    {
        // a and b share a calendar and stay apart
        const QList<IncidenceOccurrenceModel::Occurrence> input{
            copyOf(u"a"_s, u"shared"_s, 10),
            copyOf(u"b"_s, u"shared"_s, 10),
            copyOf(u"c"_s, u"shared"_s, 20),
        };
        const auto merged = IncidenceOccurrenceModel::mergeOccurrences(input);
        QCOMPARE(uids(merged), (QStringList{u"a"_s, u"b"_s}));
        QCOMPARE(merged.at(0).collectionIds, (QList<qint64>{10, 20}));
        QCOMPARE(merged.at(1).collectionIds, (QList<qint64>{10}));
    }

    void testMergeNeverMergesTasks()
    {
        // A completed and an open copy of a task both stay visible
        const QDateTime due(QDate(2040, 1, 5), QTime(10, 0));
        QList<IncidenceOccurrenceModel::Occurrence> input;
        for (const auto &[uid, collectionId, completed] : {std::tuple{u"done"_s, 10, true}, std::tuple{u"open"_s, 20, false}}) {
            auto todo = KCalendarCore::Todo::Ptr::create();
            todo->setSchedulingID(u"shared"_s, uid);
            todo->setDtDue(due);
            todo->setCompleted(completed);
            input.append({.start = due,
                          .end = due,
                          .incidence = todo,
                          .color = Qt::blue,
                          .collectionId = collectionId,
                          .allDay = false,
                          .collectionIds = {collectionId},
                          .calendarColor = Qt::blue});
        }
        QCOMPARE(uids(IncidenceOccurrenceModel::mergeOccurrences(input)), (QStringList{u"done"_s, u"open"_s}));
    }

    void testMergeAllDayEventsCompareDates()
    {
        // Same date, different time zones
        const QList<IncidenceOccurrenceModel::Occurrence> sameDate{
            allDayCopyOf(u"a"_s, 10, QDate(2040, 1, 5), QTimeZone("Europe/Berlin"_ba)),
            allDayCopyOf(u"b"_s, 20, QDate(2040, 1, 5), QTimeZone("America/New_York"_ba)),
        };
        QCOMPARE(IncidenceOccurrenceModel::mergeOccurrences(sameDate).size(), 1);

        // Same instant, different dates
        const QList<IncidenceOccurrenceModel::Occurrence> sameInstant{
            allDayCopyOf(u"a"_s, 10, QDate(2040, 1, 5), QTimeZone("Pacific/Honolulu"_ba)),
            allDayCopyOf(u"b"_s, 20, QDate(2040, 1, 6), QTimeZone("Pacific/Kiritimati"_ba)),
        };
        QCOMPARE(sameInstant.at(0).start.toMSecsSinceEpoch(), sameInstant.at(1).start.toMSecsSinceEpoch());
        QCOMPARE(IncidenceOccurrenceModel::mergeOccurrences(sameInstant).size(), 2);
    }

    // Must run last: it adds calendars and events in the range the other tests count.
    void testMergeDuplicates()
    {
        resetCalendar();

        // Lowest id, read-only (no CanChangeItem): the writable copies must still win
        const auto readOnly = createKnutCollection(u"Merge read-only"_s, Akonadi::Collection::CanCreateItem);
        const auto writable1 = createKnutCollection(u"Merge writable 1"_s, Akonadi::Collection::AllRights);
        const auto writable2 = createKnutCollection(u"Merge writable 2"_s, Akonadi::Collection::AllRights);
        QVERIFY(readOnly.isValid());
        QVERIFY(writable1.isValid());
        QVERIFY(writable2.isValid());
        QVERIFY(readOnly.id() < writable1.id() && writable1.id() < writable2.id());

        // New calendars start unchecked
        QTRY_VERIFY_WITH_TIMEOUT(m_calendar->collection(writable2.id()).isValid(), 10000);
        checkAllItems(m_calendar->checkableProxyModel());

        // One event in three calendars: one scheduling ID, three internal UIDs
        QVERIFY(createEvent(readOnly, u"__shared_ro__"_s, u"Shared meeting"_s, u"__shared__"_s));
        QVERIFY(createEvent(writable1, u"__shared_w1__"_s, u"Shared meeting"_s, u"__shared__"_s));
        QVERIFY(createEvent(writable2, u"__shared_w2__"_s, u"Shared meeting"_s, u"__shared__"_s));
        QTRY_VERIFY_WITH_TIMEOUT(m_calendar->incidence(u"__shared_ro__"_s) && m_calendar->incidence(u"__shared_w1__"_s)
                                     && m_calendar->incidence(u"__shared_w2__"_s),
                                 10000);

        IncidenceOccurrenceModel model;
        QAbstractItemModelTester modelTester(&model);
        model.setStart(Merkuro::KDateTime(m_now));
        model.setLength(m_testModelLength);
        model.setCalendar(m_calendar);

        const auto rowsWithSummary = [&model](const QString &summary) {
            QList<QModelIndex> rows;
            for (int row = 0; row < model.rowCount(); ++row) {
                const auto index = model.index(row, 0);
                if (index.data(IncidenceOccurrenceModel::Summary).toString() == summary) {
                    rows.append(index);
                }
            }
            return rows;
        };

        QTRY_COMPARE_WITH_TIMEOUT(rowsWithSummary(u"Shared meeting"_s).size(), 1, 5000);

        const auto merged = rowsWithSummary(u"Shared meeting"_s).first();
        const auto expectedIds = QList<qint64>{writable1.id(), writable2.id(), readOnly.id()};
        QCOMPARE(merged.data(IncidenceOccurrenceModel::CollectionIds).value<QList<qint64>>(), expectedIds);
        QCOMPARE(merged.data(IncidenceOccurrenceModel::IncidenceId).toString(), u"__shared_w1__"_s);
    }
};

QTEST_MAIN(IncidenceOccurrenceModelTest)
#include "incidenceoccurrencemodeltest.moc"
