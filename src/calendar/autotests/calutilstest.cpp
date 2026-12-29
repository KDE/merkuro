// SPDX-FileCopyrightText: 2023 Joshua Goins <josh@redstrate.com>
// SPDX-License-Identifier: LGPL-2.0-or-later

#include "../datetimestate.h"
#include "../utils.h"

#include <Akonadi/Collection>
#include <Akonadi/CollectionColorAttribute>
#include <KConfigGroup>
#include <KSharedConfig>
#include <QStandardPaths>
#include <QTest>
using namespace Qt::Literals::StringLiterals;
class CalendarUtilsTest : public QObject
{
    Q_OBJECT

public:
    CalendarUtilsTest() = default;
    ~CalendarUtilsTest() override = default;

private:
    CalendarUtils utils;
    QLocale m_originalLocale;

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        m_originalLocale = QLocale();
        QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));
    }

    void cleanupTestCase()
    {
        QLocale::setDefault(m_originalLocale);
    }

    void testParseDateString()
    {
        QCOMPARE(utils.parseDateString(u"1/2/2025"_s).date(), QDate(2025, 1, 2));
        QCOMPARE(utils.parseDateString(u"1/2/26"_s).date(), QDate(2026, 1, 2));
        QVERIFY(!utils.parseDateString(u"2/30/26"_s).isValid());
        QVERIFY(!utils.parseDateString(u"not a date"_s).isValid());
    }

    void testDateFormattingRoundTrip()
    {
        const QDate date(2026, 10, 2);
        const Merkuro::KDateTime dateTime(QDateTime(date, QTime(14, 30)));
        const auto text = dateTime.toLocaleDateString(QLocale::NarrowFormat);
        QCOMPARE(text, QLocale().toString(date, QLocale::NarrowFormat));
        QCOMPARE(utils.parseDateString(text).date(), date);
        QCOMPARE(dateTime.toLocaleDateString(u"yyyy-MM-dd"_s), u"2026-10-02"_s);
    }

    void testCompactHourLabel_data()
    {
        QTest::addColumn<QLocale>("locale");
        QTest::addColumn<QString>("morning");
        QTest::addColumn<QString>("afternoon");

        QTest::newRow("12 hours") << QLocale(QLocale::English, QLocale::UnitedStates) << u"9 AM"_s << u"1 PM"_s;
        QTest::newRow("24 hours") << QLocale(QLocale::German, QLocale::Germany) << u"09"_s << u"13"_s;
        QTest::newRow("dot as separator") << QLocale(QLocale::Finnish, QLocale::Finland) << u"9"_s << u"13"_s;
        QTest::newRow("letter as separator") << QLocale(QLocale::French, QLocale::Canada) << u"09 h"_s << u"13 h"_s;
    }

    void testCompactHourLabel()
    {
        QFETCH(QLocale, locale);
        QFETCH(QString, morning);
        QFETCH(QString, afternoon);

        // Some locales use a narrow no-break space
        QCOMPARE(CalendarUtils::compactHourLabel(locale, QTime(9, 0)).simplified().replace(QChar(0x202f), u' '), morning);
        QCOMPARE(CalendarUtils::compactHourLabel(locale, QTime(13, 0)).simplified().replace(QChar(0x202f), u' '), afternoon);
    }

    void testEdgeScrollSpeed_data()
    {
        QTest::addColumn<qreal>("top");
        QTest::addColumn<qreal>("pointer");
        QTest::addColumn<qreal>("moved");
        QTest::addColumn<qreal>("speed");

        // The view is 400 high with a margin of 40
        QTest::newRow("middle") << 150.0 << 200.0 << 100.0 << 0.0;
        QTest::newRow("close to the bottom") << 330.0 << 380.0 << 100.0 << 0.5;
        QTest::newRow("below the view") << 450.0 << 500.0 << 100.0 << 1.0;
        QTest::newRow("close to the top") << 30.0 << 80.0 << -100.0 << -0.25;
        QTest::newRow("top above the view") << -20.0 << 30.0 << -100.0 << -1.0;
        QTest::newRow("item lags behind the finger") << 50.0 << 20.0 << -100.0 << -0.5;
        QTest::newRow("all-day area") << -70.0 << -20.0 << -100.0 << 0.0;
        QTest::newRow("grabbed at the bottom") << 330.0 << 390.0 << 0.0 << 0.0;
        QTest::newRow("grabbed at the bottom, moved up") << 320.0 << 380.0 << -10.0 << 0.0;
        QTest::newRow("grabbed at the top") << 0.0 << 20.0 << 0.0 << 0.0;
        QTest::newRow("grabbed at the top, moved down") << 10.0 << 30.0 << 10.0 << 0.0;
        QTest::newRow("starts above the view, moved up a bit") << -200.0 << 100.0 << -10.0 << -0.25;
    }

    void testEdgeScrollSpeed()
    {
        QFETCH(qreal, top);
        QFETCH(qreal, pointer);
        QFETCH(qreal, moved);
        QFETCH(qreal, speed);

        QCOMPARE(CalendarUtils::edgeScrollSpeed(top, pointer, moved, 400, 40), speed);
    }

    void testRemindersLabel()
    {
        QCOMPARE(utils.secondsToReminderLabel(0), u"On event start"_s);

        QCOMPARE(utils.secondsToReminderLabel(300), u"5 minutes after start of event"_s);
        QCOMPARE(utils.secondsToReminderLabel(7200), u"2 hours after start of event"_s);
        QCOMPARE(utils.secondsToReminderLabel(259200), u"3 days after start of event"_s);

        QCOMPARE(utils.secondsToReminderLabel(-300), u"5 minutes before start of event"_s);
        QCOMPARE(utils.secondsToReminderLabel(-7200), u"2 hours before start of event"_s);
        QCOMPARE(utils.secondsToReminderLabel(-259200), u"3 days before start of event"_s);
    }

    void testStartOfWeekMonday()
    {
        QLocale locale(QLocale::German);
        QCOMPARE(locale.firstDayOfWeek(), Qt::Monday);

        QCOMPARE(CalendarUtils::startOfWeek(QDate(2024, 1, 17), locale.firstDayOfWeek()), QDate(2024, 1, 15));
        QCOMPARE(CalendarUtils::startOfWeek(QDate(2024, 1, 15), locale.firstDayOfWeek()), QDate(2024, 1, 15));
        QCOMPARE(CalendarUtils::startOfWeek(QDate(2024, 1, 21), locale.firstDayOfWeek()), QDate(2024, 1, 15));
    }

    void testStartOfWeekSunday()
    {
        QLocale locale(QLocale::English);
        QCOMPARE(locale.firstDayOfWeek(), Qt::Sunday);

        QCOMPARE(CalendarUtils::startOfWeek(QDate(2024, 1, 17), locale.firstDayOfWeek()), QDate(2024, 1, 14));
        QCOMPARE(CalendarUtils::startOfWeek(QDate(2024, 1, 14), locale.firstDayOfWeek()), QDate(2024, 1, 14));
        QCOMPARE(CalendarUtils::startOfWeek(QDate(2024, 1, 20), locale.firstDayOfWeek()), QDate(2024, 1, 14));
    }

    void testStartOfWeekSaturday()
    {
        QLocale locale(QLocale::Arabic);
        QCOMPARE(locale.firstDayOfWeek(), Qt::Saturday);

        QCOMPARE(CalendarUtils::startOfWeek(QDate(2024, 1, 17), locale.firstDayOfWeek()), QDate(2024, 1, 13));
        QCOMPARE(CalendarUtils::startOfWeek(QDate(2024, 1, 13), locale.firstDayOfWeek()), QDate(2024, 1, 13));
        QCOMPARE(CalendarUtils::startOfWeek(QDate(2024, 1, 19), locale.firstDayOfWeek()), QDate(2024, 1, 13));
    }

    void testWeekStartDay()
    {
        DateTimeState state;
        state.setSelectedDate(Merkuro::KDateTime(QDate(2024, 1, 17).startOfDay()));

        state.setWeekStartDay(Qt::Saturday);
        QCOMPARE(state.firstDayOfWeek().date(), QDate(2024, 1, 13));

        state.setWeekStartDay(0);
        QCOMPARE(state.weekStartDay(), QLocale().firstDayOfWeek());
    }

    void testCollectionColor()
    {
        KConfigGroup legacyColors(KSharedConfig::openConfig(), u"Resources Colors"_s);
        legacyColors.writeEntry(u"42"_s, QColor(Qt::red));

        Akonadi::Collection withAttribute(42);
        withAttribute.addAttribute(new Akonadi::CollectionColorAttribute(Qt::green));
        QCOMPARE(CalendarUtils::collectionColor(withAttribute), QColor(Qt::green));

        QCOMPARE(CalendarUtils::collectionColor(Akonadi::Collection(42)), QColor(Qt::red));

        Akonadi::Collection invalidAttribute(42);
        invalidAttribute.addAttribute(new Akonadi::CollectionColorAttribute(QColor()));
        QCOMPARE(CalendarUtils::collectionColor(invalidAttribute), QColor(Qt::red));

        QVERIFY(!CalendarUtils::collectionColor(Akonadi::Collection(43)).isValid());

        legacyColors.deleteGroup();
    }
};

QTEST_MAIN(CalendarUtilsTest)
#include "calutilstest.moc"
