// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

#include "messagelist/messagemodel.h"

#include <Akonadi/Collection>
#include <Akonadi/EntityTreeModel>
#include <Akonadi/Item>
#include <KMime/Message>
#include <QAbstractItemModelTester>
#include <QItemSelectionModel>
#include <QStandardItemModel>
#include <QStandardPaths>
#include <QTest>

using namespace Qt::Literals::StringLiterals;
using Threading = MessageList::Core::Aggregation::Threading;

namespace
{
// EntityMimeTypeFilterModel asks the column count to the EntityTreeModel.
class EntityModel : public QStandardItemModel
{
public:
    using QStandardItemModel::QStandardItemModel;

    QVariant data(const QModelIndex &index, int role) const override
    {
        if (role >= Akonadi::EntityTreeModel::ColumnCountRole
            && role % Akonadi::EntityTreeModel::TerminalUserRole == Akonadi::EntityTreeModel::ColumnCountRole) {
            return 1;
        }
        return QStandardItemModel::data(index, role);
    }
};

struct Mail {
    Akonadi::Item::Id id;
    QByteArray messageId;
    QByteArray subject;
    QByteArray date;
    QByteArray inReplyTo = {};
    QByteArray references = {};
};

QStandardItem *createRow(const Mail &mail)
{
    QByteArray content = "From: author@example.org\nMessage-ID: <" + mail.messageId + ">\nSubject: " + mail.subject + "\nDate: " + mail.date + "\n";
    if (!mail.inReplyTo.isEmpty()) {
        content += "In-Reply-To: <" + mail.inReplyTo + ">\n";
    }
    if (!mail.references.isEmpty()) {
        content += "References: " + mail.references + "\n";
    }
    content += "\nBody\n";

    auto message = std::make_shared<KMime::Message>();
    message->setContent(content);
    message->parse();

    Akonadi::Item item(mail.id);
    item.setMimeType(u"message/rfc822"_s);
    item.setPayload(message);

    auto row = new QStandardItem;
    row->setData(QVariant::fromValue(item), Akonadi::EntityTreeModel::ItemRole);
    row->setData(mail.id, Akonadi::EntityTreeModel::ItemIdRole);
    row->setData(u"message/rfc822"_s, Akonadi::EntityTreeModel::MimeTypeRole);
    return row;
}

class Fixture
{
public:
    explicit Fixture(Threading threading)
    {
        Akonadi::Collection collection(42);
        collection.setContentMimeTypes({u"message/rfc822"_s});
        mCollection = new QStandardItem;
        mCollection->setData(QVariant::fromValue(collection), Akonadi::EntityTreeModel::CollectionRole);
        mCollection->setData(collection.id(), Akonadi::EntityTreeModel::CollectionIdRole);
        mCollection->setData(Akonadi::Collection::mimeType(), Akonadi::EntityTreeModel::MimeTypeRole);
        mSource.invisibleRootItem()->appendRow(mCollection);

        model.setThreading(threading);
        model.setEntityTreeModel(&mSource);
        model.setCollectionSelectionModel(&mSelection);
    }

    void add(const QList<Mail> &mails)
    {
        for (const auto &mail : mails) {
            mCollection->appendRow(createRow(mail));
        }
    }

    void remove(Akonadi::Item::Id id)
    {
        for (int row = 0; row < mCollection->rowCount(); ++row) {
            if (mCollection->child(row)->data(Akonadi::EntityTreeModel::ItemIdRole).toLongLong() == id) {
                mCollection->removeRow(row);
                return;
            }
        }
        QFAIL("item not found");
    }

    void select()
    {
        mSelection.select(mSource.index(0, 0), QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    }

    // Serializes the tree as "id(child,child)" with siblings separated by spaces.
    [[nodiscard]] QString tree(const QModelIndex &parent = {}) const
    {
        QStringList parts;
        for (int row = 0; row < model.rowCount(parent); ++row) {
            const auto index = model.index(row, 0, parent);
            auto part = QString::number(index.data(Akonadi::EntityTreeModel::ItemRole).value<Akonadi::Item>().id());
            if (model.rowCount(index) > 0) {
                part += u'(' + tree(index).replace(u' ', u',') + u')';
            }
            parts.append(part);
        }
        return parts.join(u' ');
    }

    MessageList::MessageModel model;

private:
    EntityModel mSource;
    QItemSelectionModel mSelection{&mSource};
    QStandardItem *mCollection = nullptr;
};
}

class MessageThreadingTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
    }

    void emptyModelIsValid()
    {
        Fixture fixture(Threading::PerfectReferencesAndSubject);
        QAbstractItemModelTester tester(&fixture.model, QAbstractItemModelTester::FailureReportingMode::Fatal);
        fixture.select();
        QCOMPARE(fixture.model.rowCount(), 0);
        QVERIFY(!fixture.model.indexForItemId(1).isValid());
    }

    void flatListIsSortedByDate()
    {
        Fixture fixture(Threading::NoThreading);
        QAbstractItemModelTester tester(&fixture.model, QAbstractItemModelTester::FailureReportingMode::Fatal);
        fixture.add({
            {1, "a@example.org", "Topic", "Mon, 01 Jun 2026 10:00:00 +0000"},
            {2, "b@example.org", "Re: Topic", "Mon, 01 Jun 2026 12:00:00 +0000", "a@example.org"},
            {3, "c@example.org", "Other", "Mon, 01 Jun 2026 11:00:00 +0000"},
        });
        fixture.select();
        QTRY_COMPARE(fixture.tree(), u"2 3 1"_s);
    }

    void threadsByInReplyTo()
    {
        Fixture fixture(Threading::PerfectReferencesAndSubject);
        QAbstractItemModelTester tester(&fixture.model, QAbstractItemModelTester::FailureReportingMode::Fatal);
        fixture.add({
            {1, "a@example.org", "Topic", "Mon, 01 Jun 2026 10:00:00 +0000"},
            {2, "b@example.org", "Re: Topic", "Mon, 01 Jun 2026 12:00:00 +0000", "a@example.org"},
            {3, "c@example.org", "Re: Topic", "Mon, 01 Jun 2026 13:00:00 +0000", "b@example.org"},
            {4, "d@example.org", "Other", "Mon, 01 Jun 2026 11:00:00 +0000"},
        });
        fixture.select();
        QTRY_COMPARE(fixture.tree(), u"1(2(3)) 4"_s);

        const auto root = fixture.model.indexForItemId(1);
        QCOMPARE(fixture.model.threadRoot(fixture.model.indexForItemId(2)), root);
        QCOMPARE(fixture.model.threadRoot(fixture.model.indexForItemId(3)), root);
        QCOMPARE(fixture.model.threadRoot(root), root);
        QVERIFY(!fixture.model.threadRoot({}).isValid());
    }

    void threadsByReferences()
    {
        Fixture fixture(Threading::PerfectReferencesAndSubject);
        fixture.add({
            {1, "a@example.org", "Topic", "Mon, 01 Jun 2026 10:00:00 +0000"},
            {2, "b@example.org", "Unrelated", "Mon, 01 Jun 2026 12:00:00 +0000", {}, "<a@example.org> <missing@example.org>"},
        });
        fixture.select();
        QTRY_COMPARE(fixture.tree(), u"1(2)"_s);
    }

    void threadsBySubject()
    {
        Fixture fixture(Threading::PerfectReferencesAndSubject);
        fixture.add({
            {1, "a@example.org", "Topic", "Mon, 01 Jun 2026 10:00:00 +0000"},
            {2, "b@example.org", "Re: Topic", "Mon, 01 Jun 2026 12:00:00 +0000"},
            {3, "c@example.org", "Topic", "Mon, 01 Jun 2026 13:00:00 +0000"},
        });
        fixture.select();
        QTRY_COMPARE(fixture.tree(), u"3 1(2)"_s);
    }

    void noThreadingIgnoresHeaders()
    {
        Fixture fixture(Threading::NoThreading);
        fixture.add({
            {1, "a@example.org", "Topic", "Mon, 01 Jun 2026 10:00:00 +0000"},
            {2, "b@example.org", "Re: Topic", "Mon, 01 Jun 2026 12:00:00 +0000", "a@example.org"},
        });
        fixture.select();
        QTRY_COMPARE(fixture.tree(), u"2 1"_s);
    }

    void switchingThreadingReloads()
    {
        Fixture fixture(Threading::NoThreading);
        fixture.add({
            {1, "a@example.org", "Topic", "Mon, 01 Jun 2026 10:00:00 +0000"},
            {2, "b@example.org", "Re: Topic", "Mon, 01 Jun 2026 12:00:00 +0000", "a@example.org"},
        });
        fixture.select();
        QTRY_COMPARE(fixture.tree(), u"2 1"_s);

        fixture.model.setThreading(Threading::PerfectReferencesAndSubject);
        QTRY_COMPARE(fixture.tree(), u"1(2)"_s);
    }

    void replyArrivingAfterLoad()
    {
        Fixture fixture(Threading::PerfectReferencesAndSubject);
        QAbstractItemModelTester tester(&fixture.model, QAbstractItemModelTester::FailureReportingMode::Fatal);
        fixture.add({
            {1, "a@example.org", "Topic", "Mon, 01 Jun 2026 10:00:00 +0000"},
            {2, "b@example.org", "Other", "Mon, 01 Jun 2026 11:00:00 +0000"},
        });
        fixture.select();
        QTRY_COMPARE(fixture.tree(), u"2 1"_s);

        fixture.add({{3, "c@example.org", "Re: Topic", "Mon, 01 Jun 2026 12:00:00 +0000", "a@example.org"}});
        QTRY_COMPARE(fixture.tree(), u"1(3) 2"_s);
    }

    void parentArrivingAfterReply()
    {
        Fixture fixture(Threading::PerfectReferencesAndSubject);
        QAbstractItemModelTester tester(&fixture.model, QAbstractItemModelTester::FailureReportingMode::Fatal);
        fixture.add({
            {2, "b@example.org", "Re: Topic", "Mon, 01 Jun 2026 12:00:00 +0000", "a@example.org"},
        });
        fixture.select();
        QTRY_COMPARE(fixture.tree(), u"2"_s);

        fixture.add({{1, "a@example.org", "Topic", "Mon, 01 Jun 2026 10:00:00 +0000"}});
        QTRY_COMPARE(fixture.tree(), u"1(2)"_s);
    }

    void removingParentPromotesReplies()
    {
        Fixture fixture(Threading::PerfectReferencesAndSubject);
        QAbstractItemModelTester tester(&fixture.model, QAbstractItemModelTester::FailureReportingMode::Fatal);
        fixture.add({
            {1, "a@example.org", "Topic", "Mon, 01 Jun 2026 10:00:00 +0000"},
            {2, "b@example.org", "Re: Topic", "Mon, 01 Jun 2026 12:00:00 +0000", "a@example.org"},
        });
        fixture.select();
        QTRY_COMPARE(fixture.tree(), u"1(2)"_s);

        fixture.remove(1);
        QTRY_COMPARE(fixture.tree(), u"2"_s);
    }
};

QTEST_MAIN(MessageThreadingTest)
#include "messagethreadingtest.moc"
