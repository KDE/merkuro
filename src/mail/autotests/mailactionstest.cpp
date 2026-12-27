// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

#include "mailactions.h"

#include <Akonadi/EntityTreeModel>
#include <Akonadi/MessageFlags>
#include <KDescendantsProxyModel>
#include <QAction>
#include <QItemSelectionModel>
#include <QSignalSpy>
#include <QStandardItemModel>
#include <QStandardPaths>
#include <QTest>

using namespace Qt::Literals::StringLiterals;

namespace
{
QStandardItem *createRow(Akonadi::Item::Id id, bool read, const QList<QStandardItem *> &children = {})
{
    Akonadi::Item item(id);
    if (read) {
        item.setFlag(Akonadi::MessageFlags::Seen);
    }
    auto row = new QStandardItem;
    row->setData(QVariant::fromValue(item), Akonadi::EntityTreeModel::ItemRole);
    for (const auto child : children) {
        row->appendRow(child);
    }
    return row;
}
}

class MailActionsTest : public QObject
{
    Q_OBJECT

private:
    [[nodiscard]] Akonadi::Item::Id idAt(int row) const
    {
        return m_proxy->index(row, 0).data(Akonadi::EntityTreeModel::ItemRole).value<Akonadi::Item>().id();
    }

    std::unique_ptr<QStandardItemModel> m_source;
    std::unique_ptr<KDescendantsProxyModel> m_proxy;
    std::unique_ptr<QItemSelectionModel> m_selection;
    std::unique_ptr<MailActions> m_actions;

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
    }

    void init()
    {
        m_source = std::make_unique<QStandardItemModel>();
        m_proxy = std::make_unique<KDescendantsProxyModel>();
        m_proxy->setExpandsByDefault(false);
        m_proxy->setSourceModel(m_source.get());
        m_selection = std::make_unique<QItemSelectionModel>(m_proxy.get());
        m_actions = std::make_unique<MailActions>();
        m_actions->setSelectionModel(m_selection.get());
    }

    void cleanup()
    {
        m_actions.reset();
        m_selection.reset();
        m_proxy.reset();
        m_source.reset();
    }

    void emptyList()
    {
        QCOMPARE(m_actions->nextUnreadRow(-1), -1);
        QCOMPARE(m_actions->previousUnreadRow(-1), -1);
    }

    void moveAndCopyNeedAMessage()
    {
        MailApplication application;
        m_actions->setMailApplication(&application);
        QSignalSpy moveSpy(m_actions.get(), &MailActions::moveToRequested);
        QSignalSpy copySpy(m_actions.get(), &MailActions::copyToRequested);

        application.action(u"mail_move_to"_s)->trigger();
        application.action(u"mail_copy_to"_s)->trigger();
        QCOMPARE(moveSpy.count(), 0);
        QCOMPARE(copySpy.count(), 0);
    }

    void flatList()
    {
        for (const bool read : {true, false, true, false, true}) {
            m_source->appendRow(createRow(m_source->rowCount() + 1, read));
        }

        QCOMPARE(m_actions->nextUnreadRow(-1), 1);
        QCOMPARE(m_actions->nextUnreadRow(0), 1);
        QCOMPARE(m_actions->nextUnreadRow(1), 3);
        QCOMPARE(m_actions->nextUnreadRow(3), -1);

        QCOMPARE(m_actions->previousUnreadRow(-1), 3);
        QCOMPARE(m_actions->previousUnreadRow(4), 3);
        QCOMPARE(m_actions->previousUnreadRow(3), 1);
        QCOMPARE(m_actions->previousUnreadRow(1), -1);
    }

    void collapsedThreads_data()
    {
        QTest::addColumn<bool>("forward");
        QTest::newRow("next") << true;
        QTest::newRow("previous") << false;
    }

    void collapsedThreads()
    {
        QFETCH(bool, forward);

        // Only the message 4, two levels deep, is unread.
        m_source->appendRow(createRow(1, true));
        m_source->appendRow(createRow(2, true, {createRow(3, true, {createRow(4, false)}), createRow(5, true)}));
        m_source->appendRow(createRow(6, true, {createRow(7, true)}));
        m_source->appendRow(createRow(8, true));
        QCOMPARE(m_proxy->rowCount(), 4);

        const int row = forward ? m_actions->nextUnreadRow(0) : m_actions->previousUnreadRow(3);
        QCOMPARE(row, 3);
        QCOMPARE(idAt(row), 4);
        // The thread without unread messages stays collapsed.
        QCOMPARE(m_proxy->rowCount(), 7);

        QCOMPARE(m_actions->nextUnreadRow(row), -1);
        QCOMPARE(m_actions->previousUnreadRow(row), -1);
    }
};

QTEST_MAIN(MailActionsTest)
#include "mailactionstest.moc"
