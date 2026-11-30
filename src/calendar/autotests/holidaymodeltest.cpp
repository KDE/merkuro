// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "models/holidaymodel.h"

#include <QSignalSpy>
#include <QTest>

using namespace Qt::StringLiterals;

static Merkuro::KDateTime date(int year, int month, int day)
{
    return Merkuro::KDateTime(QDateTime(QDate(year, month, day), QTime(0, 0)));
}

class HolidayModelTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void testLoadDateRange()
    {
        HolidayModel model;
        model.setHolidayRegions({u"de_de"_s});
        QSignalSpy spy(&model, &HolidayModel::holidaysChanged);

        model.loadDateRange(date(2026, 12, 28), 7);
        QCOMPARE(spy.count(), 1);
        QVERIFY(model.isHoliday(date(2026, 12, 25)));
        QVERIFY(model.isHoliday(date(2027, 1, 1)));
        QVERIFY(!model.isHoliday(date(2026, 12, 23)));
        QVERIFY(!model.holidayNames(date(2026, 12, 25)).isEmpty());

        model.loadDateRange(date(2026, 3, 2), 42);
        QCOMPARE(spy.count(), 1);
    }

    void testSetHolidayRegions()
    {
        HolidayModel model;
        model.setHolidayRegions({u"de_de"_s});
        model.loadDateRange(date(2026, 7, 1), 31);
        QVERIFY(!model.isHoliday(date(2026, 7, 14)));

        model.setHolidayRegions({u"fr_fr"_s});
        QVERIFY(model.isHoliday(date(2026, 7, 14)));
    }
};

QTEST_GUILESS_MAIN(HolidayModelTest)

#include "holidaymodeltest.moc"
