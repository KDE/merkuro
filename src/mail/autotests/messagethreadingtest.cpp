// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

#include "messagelist/messagemodel.h"

#include <Akonadi/Collection>
#include <Akonadi/EntityTreeModel>
#include <Akonadi/Item>
#include <Akonadi/MessageFlags>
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
    QByteArray from = "author@example.org";
    bool read = false;
};

Akonadi::Item::Flags flagsFor(bool read)
{
    return read ? Akonadi::Item::Flags{Akonadi::MessageFlags::Seen} : Akonadi::Item::Flags{};
}

QStandardItem *createRow(const Mail &mail)
{
    QByteArray content = "From: " + mail.from + "\nMessage-ID: <" + mail.messageId + ">\nSubject: " + mail.subject + "\nDate: " + mail.date + "\n";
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
    item.setFlags(flagsFor(mail.read));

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
        const auto row = sourceRow(id);
        QVERIFY(row);
        mCollection->removeRow(row->row());
    }

    void setRead(Akonadi::Item::Id id, bool read)
    {
        const auto row = sourceRow(id);
        QVERIFY(row);
        auto item = row->data(Akonadi::EntityTreeModel::ItemRole).value<Akonadi::Item>();
        item.setFlags(flagsFor(read));
        // Akonadi::Item only compares ids, so QStandardItem would otherwise ignore the new value.
        row->setData(QVariant(), Akonadi::EntityTreeModel::ItemRole);
        row->setData(QVariant::fromValue(item), Akonadi::EntityTreeModel::ItemRole);
    }

    [[nodiscard]] int unread(Akonadi::Item::Id id) const
    {
        return model.unreadDescendantCount(model.indexForItemId(id));
    }

    [[nodiscard]] QStringList senders(Akonadi::Item::Id id) const
    {
        return model.threadSenders(model.indexForItemId(id));
    }

    [[nodiscard]] QDateTime threadDate(Akonadi::Item::Id id) const
    {
        return model.threadDate(model.indexForItemId(id));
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
    [[nodiscard]] QStandardItem *sourceRow(Akonadi::Item::Id id) const
    {
        for (int row = 0; row < mCollection->rowCount(); ++row) {
            if (mCollection->child(row)->data(Akonadi::EntityTreeModel::ItemIdRole).toLongLong() == id) {
                return mCollection->child(row);
            }
        }
        return nullptr;
    }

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

    void threadSummary()
    {
        Fixture fixture(Threading::PerfectReferencesAndSubject);
        fixture.add({
            {1, "a@example.org", "Topic", "Mon, 01 Jun 2026 10:00:00 +0000", {}, {}, "alice@example.org", true},
            {2, "b@example.org", "Re: Topic", "Mon, 01 Jun 2026 12:00:00 +0000", "a@example.org", {}, "bob@example.org"},
            {3, "c@example.org", "Re: Topic", "Tue, 02 Jun 2026 13:00:00 +0000", "b@example.org", {}, "alice@example.org"},
            {4, "d@example.org", "Re: Topic", "Mon, 01 Jun 2026 11:00:00 +0000", "a@example.org", {}, "carol@example.org", true},
        });
        fixture.select();
        QTRY_COMPARE(fixture.tree(), u"1(4,2(3))"_s);

        QCOMPARE(fixture.unread(1), 2);
        QCOMPARE(fixture.unread(2), 1);
        QCOMPARE(fixture.unread(3), 0);
        QCOMPARE(fixture.unread(4), 0);

        QCOMPARE(fixture.senders(1), (QStringList{u"alice@example.org"_s, u"carol@example.org"_s, u"bob@example.org"_s}));
        QCOMPARE(fixture.senders(2), (QStringList{u"bob@example.org"_s, u"alice@example.org"_s}));

        const auto newest = QDateTime(QDate(2026, 6, 2), QTime(13, 0), QTimeZone::UTC);
        QCOMPARE(fixture.threadDate(1), newest);
        QCOMPARE(fixture.threadDate(4), newest);
    }

    void threadSummaryFollowsStatusChanges()
    {
        Fixture fixture(Threading::PerfectReferencesAndSubject);
        fixture.add({
            {1, "a@example.org", "Topic", "Mon, 01 Jun 2026 10:00:00 +0000"},
            {2, "b@example.org", "Re: Topic", "Mon, 01 Jun 2026 12:00:00 +0000", "a@example.org"},
            {3, "c@example.org", "Re: Topic", "Mon, 01 Jun 2026 13:00:00 +0000", "b@example.org"},
        });
        fixture.select();
        QTRY_COMPARE(fixture.tree(), u"1(2(3))"_s);
        QCOMPARE(fixture.unread(1), 2);

        fixture.setRead(3, true);
        QTRY_COMPARE(fixture.unread(1), 1);
        QCOMPARE(fixture.unread(2), 0);

        fixture.setRead(1, true);
        fixture.setRead(3, false);
        QTRY_COMPARE(fixture.unread(2), 1);
        QCOMPARE(fixture.unread(1), 2);
    }

    void threadSummaryFollowsTreeChanges()
    {
        Fixture fixture(Threading::PerfectReferencesAndSubject);
        fixture.add({
            {1, "a@example.org", "Topic", "Mon, 01 Jun 2026 10:00:00 +0000", {}, {}, "alice@example.org"},
            {2, "b@example.org", "Re: Topic", "Mon, 01 Jun 2026 12:00:00 +0000", "a@example.org", {}, "bob@example.org"},
        });
        fixture.select();
        QTRY_COMPARE(fixture.tree(), u"1(2)"_s);
        QCOMPARE(fixture.unread(1), 1);

        fixture.add({{3, "c@example.org", "Re: Topic", "Mon, 01 Jun 2026 14:00:00 +0000", "b@example.org", {}, "carol@example.org"}});
        QTRY_COMPARE(fixture.tree(), u"1(2(3))"_s);
        QCOMPARE(fixture.unread(1), 2);
        QCOMPARE(fixture.senders(1), (QStringList{u"alice@example.org"_s, u"bob@example.org"_s, u"carol@example.org"_s}));
        QCOMPARE(fixture.threadDate(1), QDateTime(QDate(2026, 6, 1), QTime(14, 0), QTimeZone::UTC));

        // Without its parent, the last reply is threaded back to the first message by subject.
        fixture.remove(2);
        QTRY_COMPARE(fixture.tree(), u"1(3)"_s);
        QCOMPARE(fixture.unread(1), 1);
        QCOMPARE(fixture.senders(1), (QStringList{u"alice@example.org"_s, u"carol@example.org"_s}));
        QCOMPARE(fixture.threadDate(1), QDateTime(QDate(2026, 6, 1), QTime(14, 0), QTimeZone::UTC));

        fixture.remove(3);
        QTRY_COMPARE(fixture.tree(), u"1"_s);
        QCOMPARE(fixture.unread(1), 0);
        QCOMPARE(fixture.senders(1), QStringList{u"alice@example.org"_s});
        QCOMPARE(fixture.threadDate(1), QDateTime(QDate(2026, 6, 1), QTime(10, 0), QTimeZone::UTC));
    }
};

QTEST_MAIN(MessageThreadingTest)
#include "messagethreadingtest.moc"
