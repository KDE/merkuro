// SPDX-FileCopyrightText: 2026 Till Adam <till.adam@kdab.com>
// SPDX-License-Identifier: LGPL-2.0-or-later

#include "calendarapplication.h"
#include "calendarconfig.h"

#include <KirigamiActionCollection>
#include <QAction>
#include <QStandardPaths>
#include <QTest>

using namespace Qt::Literals::StringLiterals;

class CalendarApplicationTest : public QObject
{
    Q_OBJECT

private:
    static QStringList checkedActions(CalendarApplication &application, const QStringList &names)
    {
        QStringList checked;
        for (const auto &name : names) {
            const auto action = application.action(name);
            if (action && action->isChecked()) {
                checked << name;
            }
        }
        return checked;
    }

    const QStringList m_sortActions{u"todoview_sort_by_due_date"_s, u"todoview_sort_by_priority"_s, u"todoview_sort_alphabetically"_s};
    const QStringList m_orderActions{u"todoview_order_ascending"_s, u"todoview_order_descending"_s};

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
    }

    void defaultShortcutsAreUnique()
    {
        CalendarApplication application;

        QHash<QKeySequence, QString> seen;
        const auto collections = application.actionCollections();
        for (const auto collection : collections) {
            const auto actions = collection->actions();
            for (const auto action : actions) {
                const auto shortcuts = KirigamiActionCollection::defaultShortcuts(action);
                for (const auto &shortcut : shortcuts) {
                    if (shortcut.isEmpty()) {
                        continue;
                    }
                    QVERIFY2(
                        !seen.contains(shortcut),
                        qPrintable(u"%1 is the default shortcut of both %2 and %3"_s.arg(shortcut.toString(), seen.value(shortcut), action->objectName())));
                    seen.insert(shortcut, action->objectName());
                }
            }
        }
        // The loop must have seen the view actions for the check to mean anything.
        QVERIFY(!seen.key(u"open_workweek_view"_s).isEmpty());
    }

    void todoSortActionsAreExclusive()
    {
        CalendarApplication application;
        for (const auto &names : {m_sortActions, m_orderActions}) {
            for (const auto &name : names) {
                const auto action = application.action(name);
                QVERIFY2(action, qPrintable(name));
                action->setChecked(true);
                QCOMPARE(checkedActions(application, names), QStringList{name});
            }
        }
    }

    void todoSortActionsStartFromTheSettings_data()
    {
        QTest::addColumn<CalendarConfig::EnumSort>("sort");
        QTest::addColumn<bool>("ascending");
        QTest::addColumn<QString>("sortAction");
        QTest::addColumn<QString>("orderAction");

        QTest::newRow("due date, ascending") << CalendarConfig::DueTime << true << u"todoview_sort_by_due_date"_s << u"todoview_order_ascending"_s;
        QTest::newRow("priority, descending") << CalendarConfig::Priority << false << u"todoview_sort_by_priority"_s << u"todoview_order_descending"_s;
        QTest::newRow("alphabetically, ascending") << CalendarConfig::Alphabetically << true << u"todoview_sort_alphabetically"_s
                                                   << u"todoview_order_ascending"_s;
    }

    void todoSortActionsStartFromTheSettings()
    {
        QFETCH(CalendarConfig::EnumSort, sort);
        QFETCH(bool, ascending);
        QFETCH(QString, sortAction);
        QFETCH(QString, orderAction);

        {
            CalendarConfig config;
            config.setSort(sort);
            config.setAscendingOrder(ascending);
            config.save();
        }

        CalendarApplication application;
        QCOMPARE(checkedActions(application, m_sortActions), QStringList{sortAction});
        QCOMPARE(checkedActions(application, m_orderActions), QStringList{orderAction});
    }
};

QTEST_MAIN(CalendarApplicationTest)
#include "calendarapplicationtest.moc"
