// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

#include "messagelist/mailpresentationmodel.h"

#include <Akonadi/Collection>
#include <Akonadi/EntityTreeModel>
#include <Akonadi/Item>
#include <Akonadi/MessageFlags>
#include <Akonadi/MessageStatus>
#include <KMime/Message>
#include <QAbstractItemModelTester>
#include <QDataStream>
#include <QDir>
#include <QFile>
#include <QItemSelectionModel>
#include <QSignalSpy>
#include <QStandardItemModel>
#include <QStandardPaths>
#include <QTest>

#include <algorithm>

using namespace Qt::Literals::StringLiterals;
using Threading = MailPresentationModel::Threading;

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

// Thread sections are shown in the local time zone.
QString section(const QDateTime &dateTime)
{
    return AbstractMailModel::formatDate(dateTime.toLocalTime());
}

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

    // Opens the selected folder again, like when switching back to it.
    void reopen()
    {
        model.setEntityTreeModel(nullptr);
        model.setEntityTreeModel(&mSource);
    }

    void add(const QList<Mail> &mails)
    {
        for (const auto &mail : mails) {
            mCollection->appendRow(createRow(mail));
        }
    }

    [[nodiscard]] qsizetype count(const QModelIndex &parent = {}) const
    {
        qsizetype result = model.rowCount(parent);
        for (int row = 0; row < model.rowCount(parent); ++row) {
            result += count(model.index(row, 0, parent));
        }
        return result;
    }

    void removeRows(int first, int count)
    {
        mCollection->removeRows(first, count);
    }

    [[nodiscard]] QList<Akonadi::Item::Id> sourceIds() const
    {
        QList<Akonadi::Item::Id> ids;
        for (int row = 0; row < mCollection->rowCount(); ++row) {
            ids.append(mCollection->child(row)->data(Akonadi::EntityTreeModel::ItemIdRole).toLongLong());
        }
        return ids;
    }

    // Returns the item ids of the subtree below parent, checking that the
    // unread counts of each item match its children.
    [[nodiscard]] QList<Akonadi::Item::Id> checkedIds(const QModelIndex &parent = {}) const
    {
        QList<Akonadi::Item::Id> ids;
        for (int row = 0; row < model.rowCount(parent); ++row) {
            const auto index = model.index(row, 0, parent);
            ids.append(index.data(Akonadi::EntityTreeModel::ItemIdRole).toLongLong());

            int unread = 0;
            for (int childRow = 0; childRow < model.rowCount(index); ++childRow) {
                const auto child = model.index(childRow, 0, index);
                Akonadi::MessageStatus status;
                status.setStatusFromFlags(child.data(Akonadi::EntityTreeModel::ItemRole).value<Akonadi::Item>().flags());
                unread += !status.isRead() + child.data(MailPresentationModel::UnreadDescendantCountRole).toInt();
            }
            if (index.data(MailPresentationModel::UnreadDescendantCountRole).toInt() != unread) {
                qWarning() << "Wrong unread count for" << ids.last();
                return {};
            }
            ids.append(checkedIds(index));
        }
        return ids;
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

    [[nodiscard]] QModelIndex indexForItemId(Akonadi::Item::Id id, const QModelIndex &parent = {}) const
    {
        for (int row = 0; row < model.rowCount(parent); ++row) {
            const auto index = model.index(row, 0, parent);
            if (index.data(Akonadi::EntityTreeModel::ItemRole).value<Akonadi::Item>().id() == id) {
                return index;
            }
            if (const auto child = indexForItemId(id, index); child.isValid()) {
                return child;
            }
        }
        return {};
    }

    [[nodiscard]] int unread(Akonadi::Item::Id id) const
    {
        return indexForItemId(id).data(MailPresentationModel::UnreadDescendantCountRole).toInt();
    }

    [[nodiscard]] QStringList senders(Akonadi::Item::Id id) const
    {
        return indexForItemId(id).data(MailPresentationModel::ThreadSendersRole).toStringList();
    }

    [[nodiscard]] QString threadSection(Akonadi::Item::Id id) const
    {
        return indexForItemId(id).data(MailPresentationModel::ThreadSectionDateRole).toString();
    }

    void setFetching(bool fetching)
    {
        mCollection->setData(fetching ? Akonadi::EntityTreeModel::FetchingState : Akonadi::EntityTreeModel::IdleState,
                             Akonadi::EntityTreeModel::FetchStateRole);
    }

    void select()
    {
        mSelection.select(mSource.index(0, 0), QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    }

    void deselect()
    {
        mSelection.clearSelection();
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

    MailPresentationModel model;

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

QString threadingCacheDirectory()
{
    return QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + u"/messagelist/threading"_s;
}

class MessageThreadingTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QDir(threadingCacheDirectory()).removeRecursively();
    }

    void cleanup()
    {
        // Folders reopened by a test leave a threading cache behind.
        QDir(threadingCacheDirectory()).removeRecursively();
    }

    void emptyModelIsValid()
    {
        Fixture fixture(Threading::PerfectReferencesAndSubject);
        QAbstractItemModelTester tester(&fixture.model, QAbstractItemModelTester::FailureReportingMode::Fatal);
        fixture.select();
        QCOMPARE(fixture.model.rowCount(), 0);
        QVERIFY(!fixture.indexForItemId(1).isValid());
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

    void subjectlessMessageHasTitle()
    {
        Fixture fixture(Threading::NoThreading);
        fixture.add({
            {1, "a@example.org", "", "Mon, 01 Jun 2026 10:00:00 +0000"},
            {2, "b@example.org", "Topic", "Mon, 01 Jun 2026 09:00:00 +0000"},
        });
        fixture.select();
        QTRY_COMPARE(fixture.tree(), u"1 2"_s);
        QCOMPARE(fixture.indexForItemId(1).data(MailPresentationModel::TitleRole).toString(), u"No Subject"_s);
        QCOMPARE(fixture.indexForItemId(2).data(MailPresentationModel::TitleRole).toString(), u"Topic"_s);
    }

    void fetchedBatchesAppearAtOnce()
    {
        Fixture fixture(Threading::PerfectReferencesAndSubject);
        QAbstractItemModelTester tester(&fixture.model, QAbstractItemModelTester::FailureReportingMode::Fatal);
        fixture.setFetching(true);
        fixture.select();
        QTRY_VERIFY(fixture.model.isLoading());

        QSignalSpy insertSpy(&fixture.model, &QAbstractItemModel::rowsInserted);
        fixture.add({{1, "a@example.org", "Topic", "Mon, 01 Jun 2026 10:00:00 +0000"}});
        QTest::qWait(150);
        QCOMPARE(fixture.model.rowCount(), 0);
        fixture.add({{2, "b@example.org", "Re: Topic", "Mon, 01 Jun 2026 12:00:00 +0000", "a@example.org"}});
        fixture.setFetching(false);
        QTRY_COMPARE(fixture.tree(), u"1(2)"_s);
        QCOMPARE(insertSpy.count(), 0);
        QVERIFY(!fixture.model.isLoading());

        // Messages arriving later are inserted, to keep the scroll position
        fixture.add({{3, "c@example.org", "Other", "Mon, 01 Jun 2026 13:00:00 +0000"}});
        QTRY_COMPARE(fixture.tree(), u"3 1(2)"_s);
        QCOMPARE(insertSpy.count(), 1);
    }

    void emptyFolderStopsLoading()
    {
        Fixture fixture(Threading::PerfectReferencesAndSubject);
        fixture.setFetching(true);
        fixture.select();
        QTRY_VERIFY(fixture.model.isLoading());
        fixture.setFetching(false);
        QTRY_VERIFY(!fixture.model.isLoading());
        QCOMPARE(fixture.model.rowCount(), 0);
    }

    void selectingFolderAgainRebuildsThreads()
    {
        Fixture fixture(Threading::PerfectReferencesAndSubject);
        QAbstractItemModelTester tester(&fixture.model, QAbstractItemModelTester::FailureReportingMode::Fatal);
        // The parents come after their replies
        fixture.add({
            {1, "c@example.org", "Re: Topic", "Mon, 01 Jun 2026 13:00:00 +0000", "b@example.org"},
            {2, "b@example.org", "Re: Topic", "Mon, 01 Jun 2026 12:00:00 +0000", "a@example.org"},
            {3, "a@example.org", "Topic", "Mon, 01 Jun 2026 10:00:00 +0000"},
        });
        for (int i = 0; i < 3; ++i) {
            fixture.select();
            QTRY_COMPARE(fixture.tree(), u"3(2(1))"_s);
            fixture.deselect();
            QTRY_COMPARE(fixture.model.rowCount(), 0);
        }
    }

    void refillResetsModel()
    {
        Fixture fixture(Threading::PerfectReferencesAndSubject);
        QAbstractItemModelTester tester(&fixture.model, QAbstractItemModelTester::FailureReportingMode::Fatal);
        fixture.add({
            {1, "a@example.org", "Topic", "Mon, 01 Jun 2026 10:00:00 +0000"},
            {2, "b@example.org", "Re: Topic", "Mon, 01 Jun 2026 12:00:00 +0000", "a@example.org"},
        });

        fixture.select();
        QTRY_COMPARE(fixture.tree(), u"1(2)"_s);

        // Changing the threading refills the whole folder.
        QSignalSpy resetSpy(&fixture.model, &QAbstractItemModel::modelReset);
        QSignalSpy layoutSpy(&fixture.model, &QAbstractItemModel::layoutChanged);
        QSignalSpy insertSpy(&fixture.model, &QAbstractItemModel::rowsInserted);
        fixture.model.setThreading(Threading::NoThreading);
        QTRY_COMPARE(fixture.tree(), u"2 1"_s);

        // The rows appear in a reset, not one by one or through a layout change.
        QVERIFY(!resetSpy.isEmpty());
        QCOMPARE(layoutSpy.count(), 0);
        QCOMPARE(insertSpy.count(), 0);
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

        QVERIFY(fixture.indexForItemId(1).data(MailPresentationModel::IsThreadRootRole).toBool());
        QVERIFY(!fixture.indexForItemId(2).data(MailPresentationModel::IsThreadRootRole).toBool());
        QVERIFY(!fixture.indexForItemId(3).data(MailPresentationModel::IsThreadRootRole).toBool());
        QVERIFY(fixture.indexForItemId(4).data(MailPresentationModel::IsThreadRootRole).toBool());

        const auto reply = fixture.indexForItemId(2);
        QCOMPARE(reply.data(Akonadi::EntityTreeModel::ItemIdRole).toLongLong(), 2);
        QCOMPARE(reply.data(Akonadi::EntityTreeModel::MimeTypeRole).toString(), u"message/rfc822"_s);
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
        QCOMPARE(fixture.threadSection(1), section(newest));
        QCOMPARE(fixture.threadSection(4), section(newest));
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

        QSignalSpy dataChangedSpy(&fixture.model, &QAbstractItemModel::dataChanged);
        fixture.setRead(3, true);
        QTRY_COMPARE(fixture.unread(1), 1);
        const auto root = fixture.indexForItemId(1);
        QVERIFY(std::ranges::any_of(dataChangedSpy, [&root](const QList<QVariant> &arguments) {
            return arguments.at(0).toModelIndex() == root && arguments.at(2).value<QList<int>>().contains(MailPresentationModel::UnreadDescendantCountRole);
        }));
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

        QSignalSpy dataChangedSpy(&fixture.model, &QAbstractItemModel::dataChanged);
        fixture.add({{3, "c@example.org", "Re: Topic", "Mon, 01 Jun 2026 14:00:00 +0000", "b@example.org", {}, "carol@example.org"}});
        QTRY_COMPARE(fixture.tree(), u"1(2(3))"_s);
        // The thread summary of every ancestor of the new reply is notified.
        for (const auto id : {1, 2}) {
            const auto index = fixture.indexForItemId(id);
            QVERIFY(std::ranges::any_of(dataChangedSpy, [&index](const QList<QVariant> &arguments) {
                return arguments.at(0).toModelIndex() == index && arguments.at(2).value<QList<int>>().contains(MailPresentationModel::ThreadSendersRole);
            }));
        }
        QCOMPARE(fixture.unread(1), 2);
        QCOMPARE(fixture.senders(1), (QStringList{u"alice@example.org"_s, u"bob@example.org"_s, u"carol@example.org"_s}));
        QCOMPARE(fixture.threadSection(1), section(QDateTime(QDate(2026, 6, 1), QTime(14, 0), QTimeZone::UTC)));

        // Without its parent, the last reply is threaded back to the first message by subject.
        fixture.remove(2);
        QTRY_COMPARE(fixture.tree(), u"1(3)"_s);
        QCOMPARE(fixture.unread(1), 1);
        QCOMPARE(fixture.senders(1), (QStringList{u"alice@example.org"_s, u"carol@example.org"_s}));
        QCOMPARE(fixture.threadSection(1), section(QDateTime(QDate(2026, 6, 1), QTime(14, 0), QTimeZone::UTC)));

        fixture.remove(3);
        QTRY_COMPARE(fixture.tree(), u"1"_s);
        QCOMPARE(fixture.unread(1), 0);
        QCOMPARE(fixture.senders(1), QStringList{u"alice@example.org"_s});
        QCOMPARE(fixture.threadSection(1), section(QDateTime(QDate(2026, 6, 1), QTime(10, 0), QTimeZone::UTC)));
    }

    void changesWhileLoading()
    {
        // Threads of three messages: a root, a reply and a reply to the reply.
        constexpr int threadCount = 3000;
        const auto start = QDateTime(QDate(2026, 1, 1), QTime(0, 0), QTimeZone::UTC);
        QList<Mail> mails;
        for (int thread = 0; thread < threadCount; ++thread) {
            const auto id = Akonadi::Item::Id(3 * thread + 1);
            const auto topic = "Topic " + QByteArray::number(thread);
            const auto date = [&start](Akonadi::Item::Id id) {
                return start.addSecs(60 * id).toString(Qt::RFC2822Date).toLatin1();
            };
            const auto messageId = [](Akonadi::Item::Id id) {
                return QByteArray::number(id) + "@example.org";
            };
            mails.append({id, messageId(id), topic, date(id), {}, {}, "author@example.org", true});
            mails.append({id + 1, messageId(id + 1), "Re: " + topic, date(id + 1), messageId(id)});
            mails.append({id + 2, messageId(id + 2), "Re: " + topic, date(id + 2), messageId(id + 1)});
        }

        Fixture fixture(Threading::PerfectReferencesAndSubject);
        fixture.add(mails);
        fixture.select();

        // Change the folder while the first fill job is most likely still running.
        fixture.removeRows(300, 150);
        fixture.removeRows(5000, 3);
        for (const auto id : {2, 3, 7000, 8000}) {
            fixture.setRead(id, true);
        }
        fixture.remove(4);
        fixture.add({{9001 + 1, "new@example.org", "Re: Topic 1", start.addDays(30).toString(Qt::RFC2822Date).toLatin1(), "5@example.org"}});

        auto expectedIds = fixture.sourceIds();
        std::ranges::sort(expectedIds);
        QTRY_COMPARE(fixture.count(), expectedIds.size());
        auto ids = fixture.checkedIds();
        std::ranges::sort(ids);
        QCOMPARE(ids, expectedIds);

        // Untouched threads are complete.
        const auto reply = fixture.indexForItemId(9000);
        QCOMPARE(reply.parent().data(Akonadi::EntityTreeModel::ItemIdRole).toLongLong(), 8999);
        QCOMPARE(reply.parent().parent().data(Akonadi::EntityTreeModel::ItemIdRole).toLongLong(), 8998);
        QCOMPARE(fixture.unread(8998), 2);
        QCOMPARE(fixture.unread(1), 0);

        // The thread whose root was removed keeps its replies together, and gets the new reply.
        QCOMPARE(fixture.indexForItemId(6).parent().data(Akonadi::EntityTreeModel::ItemIdRole).toLongLong(), 5);
        QCOMPARE(fixture.indexForItemId(9002).parent().data(Akonadi::EntityTreeModel::ItemIdRole).toLongLong(), 5);
        QCOMPARE(fixture.unread(5), 2);
    }

    void threadingCacheRestoresThreads()
    {
        {
            Fixture fixture(Threading::PerfectReferencesAndSubject);
            fixture.add({
                {1, "a@example.org", "Topic", "Mon, 01 Jun 2026 10:00:00 +0000"},
                {2, "b@example.org", "Re: Topic", "Mon, 01 Jun 2026 12:00:00 +0000", "a@example.org"},
                {3, "c@example.org", "Re: Topic", "Mon, 01 Jun 2026 13:00:00 +0000", "b@example.org"},
                {4, "d@example.org", "Other", "Mon, 01 Jun 2026 11:00:00 +0000"},
            });
            fixture.select();
            fixture.reopen();
            QTRY_COMPARE(fixture.tree(), u"1(2(3)) 4"_s);
        }
        // The cache is saved when the folder is closed.
        QVERIFY(QFile::exists(threadingCacheDirectory() + u"/42"_s));

        // Without any threading headers, the threads can only come from the cache.
        Fixture fixture(Threading::PerfectReferencesAndSubject);
        QAbstractItemModelTester tester(&fixture.model, QAbstractItemModelTester::FailureReportingMode::Fatal);
        fixture.add({
            {1, "a@example.org", "First", "Mon, 01 Jun 2026 10:00:00 +0000"},
            {2, "b@example.org", "Second", "Mon, 01 Jun 2026 12:00:00 +0000"},
            {3, "c@example.org", "Third", "Mon, 01 Jun 2026 13:00:00 +0000"},
            {4, "d@example.org", "Fourth", "Mon, 01 Jun 2026 11:00:00 +0000"},
        });
        fixture.select();
        fixture.reopen();
        QTRY_COMPARE(fixture.tree(), u"1(2(3)) 4"_s);
        QCOMPARE(fixture.unread(1), 2);
    }

    void threadingCacheIsIgnoredWithoutThreading()
    {
        {
            Fixture fixture(Threading::PerfectReferencesAndSubject);
            fixture.add({
                {1, "a@example.org", "Topic", "Mon, 01 Jun 2026 10:00:00 +0000"},
                {2, "b@example.org", "Re: Topic", "Mon, 01 Jun 2026 12:00:00 +0000", "a@example.org"},
            });
            fixture.select();
            fixture.reopen();
            QTRY_COMPARE(fixture.tree(), u"1(2)"_s);
        }
        QVERIFY(QFile::exists(threadingCacheDirectory() + u"/42"_s));

        Fixture fixture(Threading::NoThreading);
        fixture.add({
            {1, "a@example.org", "Topic", "Mon, 01 Jun 2026 10:00:00 +0000"},
            {2, "b@example.org", "Re: Topic", "Mon, 01 Jun 2026 12:00:00 +0000", "a@example.org"},
        });
        fixture.select();
        fixture.reopen();
        QTRY_COMPARE(fixture.tree(), u"2 1"_s);
    }

    void outdatedThreadingCacheIsIgnored()
    {
        // A cache file in an older format, claiming that message 2 replies to message 3.
        QVERIFY(QDir().mkpath(threadingCacheDirectory()));
        QFile cacheFile(threadingCacheDirectory() + u"/42"_s);
        QVERIFY(cacheFile.open(QIODevice::WriteOnly));
        QDataStream stream(&cacheFile);
        stream.setVersion(QDataStream::Qt_5_15);
        stream << 1 << qint8(0) << qint8(3) << qint8(1) << 1 << qint64(2) << qint64(3);
        cacheFile.close();

        Fixture fixture(Threading::PerfectReferencesAndSubject);
        fixture.add({
            {1, "a@example.org", "Topic", "Mon, 01 Jun 2026 10:00:00 +0000"},
            {2, "b@example.org", "Re: Topic", "Mon, 01 Jun 2026 12:00:00 +0000", "a@example.org"},
            {3, "c@example.org", "Other", "Mon, 01 Jun 2026 11:00:00 +0000"},
        });
        fixture.select();
        fixture.reopen();
        QTRY_COMPARE(fixture.tree(), u"1(2) 3"_s);
    }
};

QTEST_MAIN(MessageThreadingTest)
#include "messagethreadingtest.moc"
