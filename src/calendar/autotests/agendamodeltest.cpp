// SPDX-FileCopyrightText: 2026 Carl Schwan <carlschwan@kde.org>
// SPDX-License-Identifier: LGPL-2.0-or-later

#include "models/agendamodel.h"

#include <KCalendarCore/Event>
#include <KCalendarCore/Todo>
#include <QAbstractItemModelTester>
#include <QSignalSpy>
#include <QTest>

using namespace Qt::Literals::StringLiterals;

class OccurrenceSource : public IncidenceOccurrenceModel
{
public:
    QList<Occurrence> occurrences;

    int rowCount(const QModelIndex &parent = {}) const override
    {
        return parent.isValid() ? 0 : occurrences.size();
    }

    QVariant data(const QModelIndex &index, int role) const override
    {
        const auto &oc = occurrences.at(index.row());
        switch (role) {
        case StartTime:
            return QVariant::fromValue(Merkuro::KDateTime(oc.start));
        case EndTime:
            return QVariant::fromValue(Merkuro::KDateTime(oc.end));
        case AllDay:
            return oc.allDay;
        case IncidenceId:
            return oc.incidence->uid();
        case Summary:
            return oc.incidence->summary();
        case IncidencePtr:
            return QVariant::fromValue(oc.incidence);
        case CollectionId:
            return oc.collectionId;
        default:
            return {};
        }
    }

    void refresh()
    {
        beginResetModel();
        endResetModel();
    }

    void append(const Occurrence &occurrence)
    {
        beginInsertRows({}, occurrences.size(), occurrences.size());
        occurrences.append(occurrence);
        endInsertRows();
    }

    void setLoading(bool loading)
    {
        QVERIFY(QMetaObject::invokeMethod(this, "setLoading", loading));
    }
};

class AgendaModelTest : public QObject
{
    Q_OBJECT

    static Merkuro::KDateTime date(int day)
    {
        return Merkuro::KDateTime(QDate(2040, 1, day).startOfDay());
    }

    static IncidenceOccurrenceModel::Occurrence event(const QString &uid, int day, int hour, int endDay, int endHour, bool allDay = false)
    {
        auto incidence = KCalendarCore::Event::Ptr::create();
        incidence->setUid(uid);
        incidence->setSummary(uid);
        return {QDateTime(QDate(2040, 1, day), QTime(hour, 0)), QDateTime(QDate(2040, 1, endDay), QTime(endHour, 0)), incidence, Qt::blue, 1, allDay};
    }

private Q_SLOTS:
    void sparseDaysAndNavigation()
    {
        OccurrenceSource source;
        source.setStart(date(1));
        source.setLength(31);
        source.occurrences = {event(u"first"_s, 2, 8, 2, 9), event(u"second"_s, 17, 8, 17, 9)};
        AgendaModel model;
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        model.setSourceModel(&source);
        QCOMPARE(model.rowCount(), 2);
        QCOMPARE(model.indexForDate(date(1)), 0);
        QCOMPARE(model.indexForDate(date(17)), 1);
        QCOMPARE(model.dateAt(1).date(), QDate(2040, 1, 17));
        source.occurrences.clear();
        source.refresh();
        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(model.indexForDate(date(17)), -1);
        QVERIFY(!model.dateAt(-1).isValid());
        QVERIFY(!model.dateAt(0).isValid());
    }

    void hideEmptyDaysPreference()
    {
        OccurrenceSource source;
        const auto today = QDate::currentDate();
        source.setStart(Merkuro::KDateTime(today.addDays(-3).startOfDay()));
        source.setLength(7);
        auto occurrence = event(u"event"_s, 1, 8, 1, 9);
        occurrence.start.setDate(today.addDays(2));
        occurrence.end.setDate(today.addDays(2));
        source.occurrences = {occurrence};
        AgendaModel model;
        model.setSourceModel(&source);
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        QSignalSpy changes(&model, &AgendaModel::hideEmptyDaysChanged);
        QSignalSpy resets(&model, &QAbstractItemModel::modelReset);
        QVERIFY(model.hideEmptyDays());
        QCOMPARE(model.rowCount(), 2);
        const QPersistentModelIndex anchor(model.index(1));
        model.setHideEmptyDays(false);
        QCOMPARE(model.rowCount(), 7);
        QVERIFY(anchor.isValid());
        QCOMPARE(anchor.row(), 5);
        QCOMPARE(model.dateAt(0).date(), today.addDays(-3));
        model.setHideEmptyDays(true);
        QCOMPARE(model.rowCount(), 2);
        QCOMPARE(anchor.row(), 1);
        QVERIFY(model.index(0).data(AgendaModel::EmptyRole).toBool());
        QCOMPARE(model.dateAt(0).date(), today);
        model.setHideEmptyDays(true);
        QCOMPARE(changes.count(), 2);
        QCOMPARE(resets.count(), 0);
    }

    void onlyTodayHasAnEmptyRow()
    {
        OccurrenceSource source;
        const auto today = QDate::currentDate();
        source.setStart(Merkuro::KDateTime(today.addDays(-3).startOfDay()));
        source.setLength(7);
        AgendaModel model;
        model.setSourceModel(&source);
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.dateAt(0).date(), today);
        QVERIFY(model.index(0).data(AgendaModel::EmptyRole).toBool());
        auto occurrence = event(u"today"_s, 1, 8, 1, 9);
        occurrence.start.setDate(today);
        occurrence.end.setDate(today);
        source.occurrences = {occurrence};
        source.refresh();
        QCOMPARE(model.rowCount(), 1);
        QVERIFY(!model.index(0).data(AgendaModel::EmptyRole).toBool());
        source.occurrences.clear();
        source.refresh();
        QCOMPARE(model.rowCount(), 1);
        QVERIFY(model.index(0).data(AgendaModel::EmptyRole).toBool());
    }

    void sortingAndMidnightEnd()
    {
        OccurrenceSource source;
        source.setStart(date(1));
        source.setLength(4);
        source.occurrences = {event(u"late"_s, 1, 18, 1, 19),
                              event(u"overnight"_s, 1, 22, 2, 0),
                              event(u"all-day"_s, 1, 0, 2, 0, true),
                              event(u"early"_s, 1, 8, 1, 9)};
        AgendaModel model;
        model.setSourceModel(&source);
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        QCOMPARE(model.rowCount(), 5);
        const QStringList expected{u"all-day"_s, u"early"_s, u"late"_s, u"overnight"_s, u"all-day"_s};
        for (int i = 0; i < expected.size(); ++i) {
            QCOMPARE(model.index(i).data(AgendaModel::IncidenceDataRole).toMap().value(u"text"_s).toString(), expected[i]);
        }
        QCOMPARE(model.dateAt(4).date(), QDate(2040, 1, 2));
        const auto secondDay = model.index(4).data(AgendaModel::IncidenceDataRole).toMap();
        QCOMPARE(secondDay.value(u"dayNumber"_s).toInt(), 2);
        QCOMPARE(secondDay.value(u"dayCount"_s).toInt(), 2);
        QCOMPARE(model.indexForDate(date(3)), 4);
    }

    void incrementalRangeAndUpdates()
    {
        OccurrenceSource source;
        source.setStart(date(1));
        source.setLength(31);
        source.occurrences = {event(u"recurring"_s, 4, 8, 4, 9), event(u"recurring"_s, 5, 8, 5, 9)};
        auto earlier = event(u"earlier"_s, 1, 8, 1, 9);
        earlier.start = earlier.start.addMonths(-1);
        earlier.end = earlier.end.addMonths(-1);
        auto later = event(u"later"_s, 1, 8, 1, 9);
        later.start = later.start.addMonths(1);
        later.end = later.end.addMonths(1);
        source.occurrences.append({earlier, later});
        AgendaModel model;
        model.setSourceModel(&source);
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        QSignalSpy resets(&model, &QAbstractItemModel::modelReset);
        QSignalSpy insertions(&model, &QAbstractItemModel::rowsInserted);
        const QPersistentModelIndex anchor(model.index(0));
        const auto key = model.keyAt(0);
        QVERIFY(key != model.keyAt(1));
        model.extendRange(false);
        QCOMPARE(resets.count(), 0);
        QVERIFY(!insertions.isEmpty());
        QVERIFY(anchor.isValid());
        QCOMPARE(anchor.row(), 1);
        QCOMPARE(model.indexForKey(key), anchor.row());
        QCOMPARE(model.dateAt(anchor.row()).date(), QDate(2040, 1, 4));
        model.extendRange(true);
        QCOMPARE(resets.count(), 0);
        QVERIFY(insertions.count() >= 2);
        QCOMPARE(model.dateAt(model.rowCount() - 1).date(), QDate(2040, 2, 1));
        source.occurrences[0].incidence->setSummary(u"Updated"_s);
        source.refresh();
        QVERIFY(anchor.isValid());
        QCOMPARE(anchor.data(AgendaModel::IncidenceDataRole).toMap().value(u"text"_s).toString(), u"Updated"_s);
        QCOMPARE(resets.count(), 0);
    }

    void extendRangeKeepsSharedDaysInRange_data()
    {
        QTest::addColumn<QDate>("first");
        QTest::addColumn<int>("length");
        QTest::addColumn<bool>("forward");

        QTest::newRow("backward") << QDate(2039, 12, 1) << 91 << false;
        QTest::newRow("forward") << QDate(2039, 12, 1) << 91 << true;
        QTest::newRow("forward, leap day leaves the 12 month range") << QDate(2040, 2, 1) << 366 << true;
    }

    void extendRangeKeepsSharedDaysInRange()
    {
        QFETCH(QDate, first);
        QFETCH(int, length);
        QFETCH(bool, forward);

        OccurrenceSource source;
        source.setStart(Merkuro::KDateTime(first.startOfDay()));
        source.setLength(length);
        AgendaModel model;
        model.setSourceModel(&source);

        // Each range the source passes through, the new one last
        QList<std::pair<QDate, QDate>> ranges;
        const auto record = [&source, &ranges] {
            const auto start = source.start().date();
            ranges.append({start, start.addDays(source.length())});
        };
        connect(&source, &IncidenceOccurrenceModel::startChanged, &source, record);
        connect(&source, &IncidenceOccurrenceModel::lengthChanged, &source, record);

        model.extendRange(forward);

        QVERIFY(!ranges.isEmpty());
        const auto sharedFirst = std::max(first, ranges.constLast().first);
        const auto sharedEnd = std::min(first.addDays(length), ranges.constLast().second);
        QVERIFY(sharedFirst < sharedEnd);
        for (const auto &[rangeFirst, rangeEnd] : std::as_const(ranges)) {
            QVERIFY2(rangeFirst <= sharedFirst && rangeEnd >= sharedEnd,
                     qPrintable(rangeFirst.toString(Qt::ISODate) + u" to "_s + rangeEnd.toString(Qt::ISODate)));
        }
    }

    void jumpAcrossYears()
    {
        OccurrenceSource source;
        source.occurrences = {event(u"event"_s, 1, 8, 1, 9)};
        AgendaModel model;
        model.setSourceModel(&source);
        model.loadAround(date(1));
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.dateAt(model.indexForDate(date(1))).date(), date(1).date());

        auto &occurrence = source.occurrences[0];
        occurrence.start = occurrence.start.addYears(2);
        occurrence.end = occurrence.end.addYears(2);
        source.refresh();
        QCOMPARE(model.rowCount(), 0);
        const Merkuro::KDateTime target(occurrence.start);
        model.loadAround(target);
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.dateAt(model.indexForDate(target)).date(), target.date());
    }

    void rebuildsOncePerRefresh()
    {
        OccurrenceSource source;
        AgendaModel model;
        model.setSourceModel(&source);
        model.loadAround(date(1));
        QSignalSpy rebuilt(&model, &AgendaModel::rebuilt);

        source.setLoading(true);
        source.append(event(u"first"_s, 1, 8, 1, 9));
        source.append(event(u"second"_s, 2, 8, 2, 9));
        Q_EMIT source.dataChanged(source.index(0, 0), source.index(1, 0));
        QCOMPARE(rebuilt.count(), 0);
        source.setLoading(false);
        QCOMPARE(rebuilt.count(), 1);
        QCOMPARE(model.rowCount(), 2);

        // Nothing changed, nothing to rebuild
        source.setLoading(true);
        source.setLoading(false);
        QCOMPARE(rebuilt.count(), 1);
    }

    void boundedRangeAndReordering()
    {
        OccurrenceSource source;
        AgendaModel model;
        model.setSourceModel(&source);
        model.loadAround(date(1));
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        QSignalSpy resets(&model, &QAbstractItemModel::modelReset);
        for (int i = 0; i < 24; ++i) {
            model.extendRange(true);
            QVERIFY(source.length() <= 366);
        }
        for (int i = 0; i < 24; ++i) {
            model.extendRange(false);
            QVERIFY(source.length() <= 366);
        }
        QCOMPARE(resets.count(), 0);

        source.occurrences = {event(u"early"_s, 1, 8, 1, 9), event(u"late"_s, 1, 18, 1, 19)};
        model.loadAround(date(1));
        source.refresh();
        const QPersistentModelIndex late(model.index(model.indexForDate(date(1)) + 1));
        QCOMPARE(late.data(AgendaModel::IncidenceDataRole).toMap().value(u"text"_s).toString(), u"late"_s);
        source.occurrences[1].allDay = true;
        source.refresh();
        QVERIFY(late.isValid());
        QCOMPARE(late.row(), model.indexForDate(date(1)));
        QCOMPARE(resets.count(), 0);
    }
};

QTEST_GUILESS_MAIN(AgendaModelTest)
#include "agendamodeltest.moc"
