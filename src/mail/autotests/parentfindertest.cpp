// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

#include "messagelist/parentfinder.h"
#include "messagelist/messageitem.h"

#include <QCryptographicHash>
#include <QTest>

#include <memory>

using namespace MessageList;

namespace
{
constexpr time_t day = 24 * 3600;

MD5Hash md5(const QByteArray &text)
{
    return MD5Hash(QCryptographicHash::hash(text, QCryptographicHash::Md5));
}

struct Message {
    QByteArray messageId;
    time_t date = 0;
    QByteArray inReplyTo = {};
    QByteArray references = {};
    QByteArray strippedSubject = {};
    bool subjectIsPrefixed = false;
};

std::unique_ptr<MessageItem> createItem(const Message &message)
{
    auto item = std::make_unique<MessageItem>();
    item->setMessageIdMD5(md5(message.messageId));
    item->setDate(message.date);
    item->setMaxDate(message.date);
    if (!message.inReplyTo.isEmpty()) {
        item->setInReplyToIdMD5(md5(message.inReplyTo));
    }
    if (!message.references.isEmpty()) {
        item->setReferencesIdMD5(md5(message.references));
    }
    if (!message.strippedSubject.isEmpty()) {
        item->setStrippedSubjectMD5(md5(message.strippedSubject));
    }
    item->setSubjectIsPrefixed(message.subjectIsPrefixed);
    return item;
}
}

class ParentFinderTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void findsParentByInReplyTo()
    {
        ParentFinder finder;
        const auto parent = createItem({"parent", 10 * day});
        finder.addMessage(parent.get());

        const auto reply = createItem({"reply", 11 * day, "parent", "parent"});
        QCOMPARE(finder.findParent(reply.get()), parent.get());
        QCOMPARE(reply->threadingStatus(), MessageItem::PerfectParentFound);
        QCOMPARE(finder.messageWithId(md5("parent")), parent.get());
    }

    void findsParentByReferences()
    {
        ParentFinder finder;
        const auto parent = createItem({"parent", 10 * day});
        finder.addMessage(parent.get());

        const auto reply = createItem({"reply", 11 * day, "missing", "parent"});
        QCOMPARE(finder.findParent(reply.get()), parent.get());
        QCOMPARE(reply->threadingStatus(), MessageItem::ImperfectParentFound);
    }

    void findsOldestMessageWithTheSameReferences()
    {
        ParentFinder finder;
        const auto newer = createItem({"newer", 12 * day, {}, "missing"});
        const auto older = createItem({"older", 11 * day, {}, "missing"});
        finder.addMessage(newer.get());
        finder.addMessage(older.get());

        const auto reply = createItem({"reply", 13 * day, {}, "missing"});
        QCOMPARE(finder.findParent(reply.get()), older.get());
        QCOMPARE(reply->threadingStatus(), MessageItem::ImperfectParentFound);
    }

    void reportsMissingParents()
    {
        ParentFinder finder;

        const auto reply = createItem({"reply", 10 * day, "missing"});
        QCOMPARE(finder.findParent(reply.get()), nullptr);
        QCOMPARE(reply->threadingStatus(), MessageItem::ParentMissing);

        const auto prefixed = createItem({"prefixed", 10 * day, {}, {}, "Topic", true});
        QCOMPARE(finder.findParent(prefixed.get()), nullptr);
        QCOMPARE(prefixed->threadingStatus(), MessageItem::ParentMissing);

        const auto standalone = createItem({"standalone", 10 * day, {}, {}, "Topic"});
        QCOMPARE(finder.findParent(standalone.get()), nullptr);
        QCOMPARE(standalone->threadingStatus(), MessageItem::NonThreadable);
    }

    void rejectsCircularReferences()
    {
        ParentFinder finder;
        auto message = createItem({"message", 10 * day, "child"});
        auto child = createItem({"child", 11 * day, "message"});
        const auto childPointer = child.get();
        child->setParent(message.get());
        message->appendChildItem(nullptr, child.release());
        finder.addMessage(message.get());
        finder.addMessage(childPointer);

        QCOMPARE(finder.findParent(message.get()), nullptr);
        QCOMPARE(message->threadingStatus(), MessageItem::NonThreadable);

        const auto selfReferencing = createItem({"self", 10 * day, "self"});
        finder.addMessage(selfReferencing.get());
        QCOMPARE(finder.findParent(selfReferencing.get()), nullptr);
        QCOMPARE(selfReferencing->threadingStatus(), MessageItem::NonThreadable);

        // Clean up the index before the messages are deleted.
        finder.clear();
    }

    void guessesParentBySubject()
    {
        ParentFinder finder;
        const auto tooOld = createItem({"too-old", 10 * day, {}, {}, "Topic"});
        const auto older = createItem({"older", 60 * day, {}, {}, "Topic"});
        const auto closest = createItem({"closest", 61 * day, {}, {}, "Topic"});
        const auto tooRecent = createItem({"too-recent", 62 * day - 60, {}, {}, "Topic"});
        const auto newer = createItem({"newer", 63 * day, {}, {}, "Topic"});
        const auto otherSubject = createItem({"other", 61 * day + 60, {}, {}, "Other"});
        for (const auto &item : {tooOld.get(), older.get(), closest.get(), tooRecent.get(), newer.get(), otherSubject.get()}) {
            finder.addMessage(item);
        }

        // The closest older message with the same subject, at least two minutes and at most six weeks older.
        const auto reply = createItem({"reply", 62 * day, {}, {}, "Topic", true});
        QCOMPARE(finder.guessParent(reply.get()), closest.get());
        QCOMPARE(reply->threadingStatus(), MessageItem::ImperfectParentFound);

        const auto lonelyReply = createItem({"lonely", 62 * day, {}, {}, "Nothing", true});
        QCOMPARE(finder.guessParent(lonelyReply.get()), nullptr);
        QCOMPARE(lonelyReply->threadingStatus(), MessageItem::ParentMissing);
    }

    void tracksMessagesWaitingForTheirParent()
    {
        ParentFinder finder;
        const auto parent = createItem({"parent", 10 * day});
        const auto reply = createItem({"reply", 11 * day, "parent"});
        const auto otherReply = createItem({"other-reply", 12 * day, "parent"});

        QVERIFY(finder.messagesWaitingFor(parent.get()).isEmpty());

        finder.addWaitingForParent(reply.get());
        finder.addWaitingForParent(reply.get());
        finder.addWaitingForParent(otherReply.get());
        QVERIFY(finder.isWaitingForParent(reply.get()));
        auto waiting = finder.messagesWaitingFor(parent.get());
        std::ranges::sort(waiting);
        auto expected = QList<MessageItem *>{reply.get(), otherReply.get()};
        std::ranges::sort(expected);
        QCOMPARE(waiting, expected);

        finder.removeWaitingForParent(reply.get());
        QVERIFY(!finder.isWaitingForParent(reply.get()));
        QCOMPARE(finder.messagesWaitingFor(parent.get()), QList<MessageItem *>{otherReply.get()});

        // Messages without In-Reply-To header can't wait for their parent.
        const auto standalone = createItem({"standalone", 10 * day});
        finder.addWaitingForParent(standalone.get());
        QVERIFY(!finder.isWaitingForParent(standalone.get()));
    }

    void removesMessages()
    {
        ParentFinder finder;
        const auto parent = createItem({"parent", 10 * day, {}, "root", "Topic"});
        finder.addMessage(parent.get());

        const auto waiting = createItem({"waiting", 11 * day, "missing"});
        finder.addMessage(waiting.get());
        finder.addWaitingForParent(waiting.get());
        const auto alsoWaiting = createItem({"also-waiting", 12 * day, "missing"});
        finder.addMessage(alsoWaiting.get());
        finder.addWaitingForParent(alsoWaiting.get());

        finder.removeMessage(parent.get());
        finder.removeMessage(waiting.get());
        QCOMPARE(finder.messageWithId(md5("parent")), nullptr);
        QVERIFY(!finder.isWaitingForParent(waiting.get()));
        // The other reply to the same missing message still waits for it.
        QVERIFY(finder.isWaitingForParent(alsoWaiting.get()));

        const auto reply = createItem({"reply", 12 * day, {}, "root", "Topic", true});
        QCOMPARE(finder.findParent(reply.get()), nullptr);
        QCOMPARE(finder.guessParent(reply.get()), nullptr);
    }

    void keepsTheOtherCopyOfARemovedMessage()
    {
        ParentFinder finder;
        const auto copy = createItem({"message", 10 * day});
        const auto otherCopy = createItem({"message", 10 * day});
        const auto thirdCopy = createItem({"message", 10 * day});
        for (const auto &item : {copy.get(), otherCopy.get(), thirdCopy.get()}) {
            finder.addMessage(item);
        }

        finder.removeMessage(thirdCopy.get());
        const auto found = finder.messageWithId(md5("message"));
        QVERIFY(found == copy.get() || found == otherCopy.get());
        finder.removeMessage(copy.get());
        QCOMPARE(finder.messageWithId(md5("message")), otherCopy.get());
        finder.removeMessage(otherCopy.get());
        QCOMPARE(finder.messageWithId(md5("message")), nullptr);
    }

    void doesNotIndexMessagesWithoutMessageId()
    {
        ParentFinder finder;
        MessageItem message;
        finder.addMessage(&message);
        QCOMPARE(finder.messageWithId(MD5Hash()), nullptr);
    }
};

QTEST_GUILESS_MAIN(ParentFinderTest)
#include "parentfindertest.moc"
