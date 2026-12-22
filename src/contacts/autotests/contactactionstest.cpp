// SPDX-FileCopyrightText: 2026 Till Adam <till.adam@kdab.com>
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "../contactactions.h"
#include "../contactapplication.h"

#include <QAction>
#include <QItemSelectionModel>
#include <QStandardItemModel>
#include <QStandardPaths>
#include <QTest>

using namespace Qt::Literals::StringLiterals;

class ContactActionsTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
    }

    void editFollowsSelectionSize()
    {
        ContactApplication application;
        ContactActions actions;
        actions.setContactApplication(&application);
        QStandardItemModel model(3, 1);
        QItemSelectionModel selectionModel(&model);
        actions.setSelectionModel(&selectionModel);
        const auto editAction = application.action(u"contact_edit"_s);
        QVERIFY(editAction);
        QVERIFY(editAction->isEnabled());

        selectionModel.select(QItemSelection(model.index(0, 0), model.index(1, 0)), QItemSelectionModel::ClearAndSelect);
        QVERIFY(!editAction->isEnabled());

        selectionModel.select(model.index(2, 0), QItemSelectionModel::ClearAndSelect);
        QVERIFY(editAction->isEnabled());
    }
};

QTEST_MAIN(ContactActionsTest)
#include "contactactionstest.moc"
