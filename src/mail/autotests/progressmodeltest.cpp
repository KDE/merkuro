// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

#include "../progressmodel.h"

#include <QAbstractItemModelTester>
#include <QSignalSpy>
#include <QTest>

using namespace Akonadi::Quick;
using namespace Qt::Literals::StringLiterals;

class ProgressModelTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void testItems()
    {
        ProgressModel model;
        QAbstractItemModelTester tester(&model);
        QVERIFY(!model.working());

        model.setItem(u"a"_s, u"Account"_s, u"Syncing"_s);
        QCOMPARE(model.rowCount(), 1);
        QVERIFY(model.working());

        model.setItem(u"a"_s, u"Account"_s, u"Fetching"_s);
        QCOMPARE(model.rowCount(), 1);
        const auto index = model.index(0);
        QCOMPARE(index.data(ProgressModel::IdRole).toString(), u"a"_s);
        QCOMPARE(index.data(Qt::DisplayRole).toString(), u"Account"_s);
        QCOMPARE(index.data(ProgressModel::StatusRole).toString(), u"Fetching"_s);

        model.removeItem(u"unknown"_s);
        QCOMPARE(model.rowCount(), 1);
        model.removeItem(u"a"_s);
        QCOMPARE(model.rowCount(), 0);
        QVERIFY(!model.working());
    }

    void testOverallProgress()
    {
        ProgressModel model;
        model.setItem(u"a"_s, u"A"_s, {});
        model.setItemProgress(u"a"_s, 40);
        QCOMPARE(model.progress(), 40);

        // Agents report -1 when they have no progress information
        model.setItemProgress(u"a"_s, -1);
        QCOMPARE(model.progress(), 40);

        model.setItem(u"b"_s, u"B"_s, {});
        model.setItemProgress(u"b"_s, 70);
        QVERIFY(model.indeterminate());

        model.removeItem(u"a"_s);
        QVERIFY(!model.indeterminate());
        QCOMPARE(model.progress(), 70);
    }

    void testCancel()
    {
        ProgressModel model;
        QSignalSpy spy(&model, &ProgressModel::cancelRequested);
        model.setItem(u"a"_s, u"A"_s, u"Syncing"_s);

        model.cancelItem(u"unknown"_s);
        QCOMPARE(spy.count(), 0);

        model.cancelItem(u"a"_s);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.first().first().toString(), u"a"_s);
        QVERIFY(model.index(0).data(ProgressModel::StatusRole).toString() != u"Syncing"_s);
    }
};

QTEST_GUILESS_MAIN(ProgressModelTest)

#include "progressmodeltest.moc"
