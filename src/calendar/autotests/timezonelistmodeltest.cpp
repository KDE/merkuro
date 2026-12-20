// SPDX-FileCopyrightText: 2026 KDE contributors
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "../models/timezonelistmodel.h"
#include "../models/timezonefilterproxymodel.h"

#include <QAbstractItemModelTester>
#include <QGuiApplication>
#include <QLocale>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QTest>
#include <QTimeZone>
#include <QUrl>

#include <memory>

using namespace Qt::StringLiterals;

class TimeZoneTarget : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QByteArray timeZone READ timeZone WRITE setTimeZone NOTIFY timeZoneChanged)

public:
    QByteArray timeZone() const
    {
        return m_timeZone;
    }

    void setTimeZone(const QByteArray &timeZone)
    {
        if (m_timeZone == timeZone) {
            return;
        }
        m_timeZone = timeZone;
        Q_EMIT timeZoneChanged();
    }

Q_SIGNALS:
    void timeZoneChanged();

private:
    QByteArray m_timeZone;
};

class TimeZoneListModelTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        // The filter searches display names, which the platform localizes
        QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));
    }

    void testTimezoneLookupForEveryRow()
    {
        TimeZoneListModel model;
        QAbstractItemModelTester modelTester(&model);
        QVERIFY(model.rowCount() > 0);

        for (int row = 0; row < model.rowCount(); ++row) {
            const auto index = model.index(row, 0);
            QVERIFY(index.isValid());

            const auto id = index.data(TimeZoneListModel::IdRole).toString();
            const auto matchingRow = model.getTimeZoneRow(id.toUtf8());
            QVERIFY(matchingRow >= 0 && matchingRow < model.rowCount());
            QCOMPARE(model.index(matchingRow, 0).data(TimeZoneListModel::IdRole).toString(), id);
        }
    }

    void testNoDuplicateZones()
    {
        TimeZoneListModel model;
        QAbstractItemModelTester tester(&model);
        QList<QByteArray> seen;
        for (int row = 0; row < model.rowCount(); ++row) {
            const auto id = model.zoneIdAtRow(row);
            QVERIFY2(!seen.contains(id), qPrintable(QString::fromUtf8(id)));
            seen.append(id);
        }
    }

    void testFirstRowIsLocalTimeZone()
    {
        TimeZoneListModel model;
        QCOMPARE(model.index(0, 0).data(TimeZoneListModel::IdRole).toByteArray(), QTimeZone::systemTimeZone().id());
    }

    void testProxyFilter()
    {
        TimeZoneListModel model;
        TimeZoneFilterProxyModel proxy;
        proxy.setSourceModel(&model);
        QAbstractItemModelTester proxyTester(&proxy);
        const auto fullCount = model.rowCount();
        QVERIFY(fullCount > 0);
        QCOMPARE(proxy.rowCount(), fullCount);

        proxy.setFilterText(u"Dublin"_s);
        QVERIFY(proxy.rowCount() < fullCount);
        QVERIFY(proxy.rowCount() >= 1);
        for (int row = 0; row < proxy.rowCount(); ++row) {
            QVERIFY(proxy.index(row, 0).data(Qt::DisplayRole).toString().contains(u"Dublin"_s, Qt::CaseInsensitive));
        }
        QCOMPARE(proxy.zoneIdAtRow(proxy.getTimeZoneRow("Europe/Dublin")), QByteArray("Europe/Dublin"));

        // An exact zone ID shows only that zone, not every zone containing it
        proxy.setFilterText(u"utc"_s);
        QCOMPARE(proxy.rowCount(), 1);
        QCOMPARE(proxy.zoneIdAtRow(0), QByteArray("UTC"));

        // tzdata lists EST; macOS doesn't
        if (QTimeZone::availableTimeZoneIds().contains("EST")) {
            proxy.setFilterText(u"est"_s);
            QCOMPARE(proxy.rowCount(), 1);
            QCOMPARE(proxy.zoneIdAtRow(0), QByteArray("EST"));
        }

        proxy.setFilterText(u"No such place"_s);
        QCOMPARE(proxy.rowCount(), 0);

        proxy.setFilterText(QString());
        QCOMPARE(proxy.rowCount(), fullCount);
    }

    void testProxyCountryMatching()
    {
        TimeZoneListModel model;
        TimeZoneFilterProxyModel proxy;
        proxy.setSourceModel(&model);

        proxy.setFilterText(u"Ireland"_s);
        QVERIFY(proxy.rowCount() >= 1);
        QCOMPARE(proxy.zoneIdAtRow(proxy.getTimeZoneRow("Europe/Dublin")), QByteArray("Europe/Dublin"));
        for (int row = 0; row < proxy.rowCount(); ++row) {
            QCOMPARE(QTimeZone(proxy.zoneIdAtRow(row)).territory(), QLocale::Ireland);
        }

        proxy.setFilterText(u"Eastern"_s);
        QCOMPARE(proxy.zoneIdAtRow(proxy.getTimeZoneRow("America/New_York")), QByteArray("America/New_York"));
    }

    void testProxyDisplayNameMatching()
    {
        TimeZoneListModel model;
        TimeZoneFilterProxyModel proxy;
        proxy.setSourceModel(&model);

        // Neither the ID, the territory nor tzdata's comment ("Germany (most areas)") says this
        proxy.setFilterText(u"Central European"_s);
        QCOMPARE(proxy.zoneIdAtRow(proxy.getTimeZoneRow("Europe/Berlin")), QByteArray("Europe/Berlin"));

        // Not part of any zone's name: on macOS QTimeZone::comment() is
        // "<id> (<abbreviation>) offset <seconds>", and zones without a territory
        // used to match QLocale::territoryToString(AnyTerritory), "Default"
        for (const auto &text : {u"offset"_s, u"default"_s}) {
            proxy.setFilterText(text);
            QCOMPARE(proxy.rowCount(), 0);
        }
    }

    void testDisplayNameForZone()
    {
        TimeZoneListModel model;
        QCOMPARE(model.displayNameForZone("Europe/Dublin"), u"Europe/Dublin"_s);
        QCOMPARE(model.displayNameForZone(QByteArray()), model.index(0, 0).data(Qt::DisplayRole).toString());
        QCOMPARE(model.zoneIdAtRow(model.getTimeZoneRow("Europe/Dublin")), QByteArray("Europe/Dublin"));
        QVERIFY(model.zoneIdAtRow(model.rowCount()).isEmpty());
    }

    void testComboBoxCurrentValueForEveryTimezone()
    {
        TimeZoneListModel model;
        TimeZoneTarget target;
        QQmlEngine engine;
        engine.rootContext()->setContextProperty(u"timeZonesModel"_s, &model);
        engine.rootContext()->setContextProperty(u"target"_s, &target);

        QQmlComponent component(&engine);
        component.setData(R"qml(
            import QtQuick
            import QtQuick.Controls

            Item {
                ComboBox {
                    id: comboBox
                    model: timeZonesModel
                    textRole: "displayName"
                    valueRole: "id"
                    currentIndex: timeZonesModel.getTimeZoneRow("UTC")
                    onCurrentValueChanged: target.timeZone = currentValue
                }

                property alias selectedIndex: comboBox.currentIndex
            }
        )qml",
                          QUrl(u"Test.qml"_s));

        std::unique_ptr<QObject> object(component.create());
        QVERIFY2(object, qPrintable(component.errorString()));

        for (int row = 0; row < model.rowCount(); ++row) {
            const auto id = model.index(row, 0).data(TimeZoneListModel::IdRole).toString().toUtf8();
            QVERIFY(object->setProperty("selectedIndex", row));
            QTRY_COMPARE(target.timeZone(), id);
        }
    }
};

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    TimeZoneListModelTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "timezonelistmodeltest.moc"
