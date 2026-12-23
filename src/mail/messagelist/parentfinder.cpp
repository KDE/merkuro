/******************************************************************************
 *
 *  SPDX-FileCopyrightText: 2008 Szymon Tomasz Stefanek <pragma@kvirc.net>
 *  SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 *******************************************************************************/

#include "parentfinder.h"

#include "messageitem.h"
#include "messagelist_debug.h"

#include <algorithm>

using namespace MessageList;

// a helper class used to sort the messages by date
class MessageLessThanByDate
{
public:
    inline bool operator()(const MessageItem *mi1, const MessageItem *mi2) const
    {
        if (mi1->date() < mi2->date()) { // likely
            return true;
        }
        if (mi1->date() > mi2->date()) { // likely
            return false;
        }
        // dates are equal, compare by pointer
        return mi1 < mi2;
    }
};

namespace
{
// The lists in the subject and references based threading caches are sorted by date, and if dates
// are equal then by pointer value. Sorting by date is used to optimize the parent lookup in
// guessParent().
//
// WARNING: If the message date changes for some reason then the cache may become unsorted.
//          For this reason the message about to be changed must be first removed from the
//          cache and then reinserted.
void addToSortedCache(QHash<MD5Hash, QList<MessageItem *>> &cache, MD5Hash key, MessageItem *mi)
{
    auto &messages = cache[key];
    Q_ASSERT(!messages.contains(mi));
    messages.insert(std::lower_bound(messages.begin(), messages.end(), mi, MessageLessThanByDate()), mi);
}

// The message must be in the cache.
void removeFromSortedCache(QHash<MD5Hash, QList<MessageItem *>> &cache, MD5Hash key, MessageItem *mi)
{
    const auto messages = cache.find(key);
    Q_ASSERT(messages != cache.end());

    const auto it = std::lower_bound(messages->begin(), messages->end(), mi, MessageLessThanByDate());
    Q_ASSERT(it != messages->end() && *it == mi);
    messages->erase(it);

    if (messages->isEmpty()) {
        cache.erase(messages);
    }
}
}

void ParentFinder::addMessage(MessageItem *mi)
{
    addToSortedCache(mMessagesByReferencesId, mi->referencesIdMD5(), mi);
    addToSortedCache(mMessagesBySubject, mi->strippedSubjectMD5(), mi);
    // Never looked up, and all the messages without Message-Id would share this key
    if (!mi->messageIdMD5().isEmpty()) {
        mMessagesById.insert(mi->messageIdMD5(), mi);
    }
}

void ParentFinder::removeMessage(MessageItem *mi)
{
    mMessagesById.remove(mi->messageIdMD5(), mi);
    removeFromSortedCache(mMessagesByReferencesId, mi->referencesIdMD5(), mi);
    removeFromSortedCache(mMessagesBySubject, mi->strippedSubjectMD5(), mi);

    // If this message wasn't perfectly parented then it might still wait for its parent.
    switch (mi->threadingStatus()) {
    case MessageItem::ImperfectParentFound:
    case MessageItem::ParentMissing:
        if (!mi->inReplyToIdMD5().isEmpty()) {
            mMessagesByInReplyToId.remove(mi->inReplyToIdMD5(), mi);
        }
        break;
    default:
        Q_ASSERT(!isWaitingForParent(mi));
        break;
    }
}

MessageItem *ParentFinder::messageWithId(MD5Hash id) const
{
    return mMessagesById.value(id, nullptr);
}

MessageItem *ParentFinder::findParent(MessageItem *mi) const
{
    // This function attempts to find a thread parent for the item "mi"
    // which actually may already have a children subtree.

    // Forged or plain broken message trees are dangerous here.
    // For example, a message tree with circular references like
    //
    //        Message mi, Id=1, In-Reply-To=2
    //          Message childOfMi, Id=2, In-Reply-To=1
    //
    // is perfectly possible and will cause us to find childOfMi
    // as parent of mi. This will then create a loop in the message tree
    // (which will then no longer be a tree in fact) and cause us to freeze
    // once we attempt to climb the parents. We need to take care of that.

    bool bMessageWasThreadable = false;
    MessageItem *pParent;

    // First of all try to find a "perfect parent", that is the message for that
    // we have the ID in the "In-Reply-To" field. This is actually done by using
    // MD5 caches of the message ids because of speed. Collisions are very unlikely.

    MD5Hash md5 = mi->inReplyToIdMD5();
    if (!md5.isEmpty()) {
        // have an In-Reply-To field MD5
        pParent = mMessagesById.value(md5, nullptr);
        if (pParent) {
            // Take care of circular references
            if ((mi == pParent) // self referencing message
                || ((mi->childItemCount() > 0) // mi already has children, this is fast to determine
                    && pParent->hasAncestor(mi) // pParent is in the mi's children tree
                    )) {
                qCWarning(MESSAGELIST_LOG) << "Circular In-Reply-To reference loop detected in the message tree";
                mi->setThreadingStatus(MessageItem::NonThreadable);
                return nullptr; // broken message: throw it away
            }
            mi->setThreadingStatus(MessageItem::PerfectParentFound);
            return pParent; // got a perfect parent for this message
        }

        // got no perfect parent
        bMessageWasThreadable = true; // but the message was threadable
    }

    // Try to use the "References" field. In fact we have the MD5 of the
    // (n-1)th entry in References.
    //
    // Original rationale from KMHeaders:
    //
    // If we don't have a replyToId, or if we have one and the
    // corresponding message is not in this folder, as happens
    // if you keep your outgoing messages in an OUTBOX, for
    // example, try the list of references, because the second
    // to last will likely be in this folder. replyToAuxIdMD5
    // contains the second to last one.

    md5 = mi->referencesIdMD5();
    if (!md5.isEmpty()) {
        pParent = mMessagesById.value(md5, nullptr);
        if (pParent) {
            // Take care of circular references
            if ((mi == pParent) // self referencing message
                || ((mi->childItemCount() > 0) // mi already has children, this is fast to determine
                    && pParent->hasAncestor(mi) // pParent is in the mi's children tree
                    )) {
                qCWarning(MESSAGELIST_LOG) << "Circular reference loop detected in the message tree";
                mi->setThreadingStatus(MessageItem::NonThreadable);
                return nullptr; // broken message: throw it away
            }
            mi->setThreadingStatus(MessageItem::ImperfectParentFound);
            return pParent; // got an imperfect parent for this message
        }

        const auto messagesWithTheSameReferences = mMessagesByReferencesId.constFind(md5);
        if (messagesWithTheSameReferences != mMessagesByReferencesId.cend()) {
            Q_ASSERT(!messagesWithTheSameReferences->isEmpty());

            pParent = messagesWithTheSameReferences->first();
            if (mi != pParent && (mi->childItemCount() == 0 || !pParent->hasAncestor(mi))) {
                mi->setThreadingStatus(MessageItem::ImperfectParentFound);
                return pParent;
            }
        }

        // got no imperfect parent
        bMessageWasThreadable = true; // but the message was threadable
    }

    // We are supposed to do subject based threading but we can't do it now.
    // This is because the subject based threading *may* be wrong and waste
    // time by creating circular references (that we'd need to detect and fix).
    // We first try the perfect and references based threading on all the messages
    // and then run subject based threading only on the remaining ones.

    mi->setThreadingStatus((bMessageWasThreadable || mi->subjectIsPrefixed()) ? MessageItem::ParentMissing : MessageItem::NonThreadable);
    return nullptr;
}

MessageItem *ParentFinder::guessParent(MessageItem *mi) const
{
    // This function implements subject based threading
    // It attempts to guess a thread parent for the item "mi"
    // which actually may already have a children subtree.

    // We have all the problems of findParent() plus the fact that
    // we're actually guessing (and often we may be *wrong*).

    Q_ASSERT(mi->subjectIsPrefixed()); // caller must take care of this
    Q_ASSERT(mi->threadingStatus() == MessageItem::ParentMissing);

    // Do subject based threading
    const auto md5 = mi->strippedSubjectMD5();
    if (!md5.isEmpty()) {
        const auto messagesWithTheSameStrippedSubject = mMessagesBySubject.constFind(md5);

        if (messagesWithTheSameStrippedSubject != mMessagesBySubject.cend()) {
            Q_ASSERT(!messagesWithTheSameStrippedSubject->isEmpty());

            // Need to find the message with the maximum date lower than the one of this message

            auto maxTime = (time_t)0;
            MessageItem *pParent = nullptr;

            // Here'we re really guessing so circular references are possible
            // even on perfectly valid trees. This is why we don't consider it
            // an error but just continue searching.

            // FIXME: This might be speed up with an initial binary search (?)
            // ANSWER: No. We can't rely on date order (as it can be updated on the fly...)
            for (const auto it : *messagesWithTheSameStrippedSubject) {
                int delta = mi->date() - it->date();

                // We don't take into account messages with a delta smaller than 120.
                // Assuming that our date() values are correct (that is, they take into
                // account timezones etc..) then one usually needs more than 120 seconds
                // to answer to a message. Better safe than sorry.

                // This check also includes negative deltas so messages later than mi aren't considered

                if (delta < 120) {
                    break; // The list is ordered by date (ascending) so we can stop searching here
                }

                // About the "magic" 3628899 value here comes a Till's comment from the original KMHeaders:
                //
                //   "Parents more than six weeks older than the message are not accepted. The reasoning being
                //   that if a new message with the same subject turns up after such a long time, the chances
                //   that it is still part of the same thread are slim. The value of six weeks is chosen as a
                //   result of a poll conducted on kde-devel, so it's probably bogus. :)"

                if (delta < 3628899) {
                    // Compute the closest.
                    if ((maxTime < it->date())) {
                        // This algorithm *can* be (and often is) wrong.
                        // Take care of circular threading which is really possible at this level.
                        // If mi contains "it" inside its children subtree then we have
                        // found such a circular threading problem.

                        // Note that here we can't have it == mi because of the delta >= 120 check above.

                        if ((mi->childItemCount() == 0) || !it->hasAncestor(mi)) {
                            maxTime = it->date();
                            pParent = it;
                        }
                    }
                }
            }

            if (pParent) {
                mi->setThreadingStatus(MessageItem::ImperfectParentFound);
                return pParent; // got an imperfect parent for this message
            }
        }
    }

    return nullptr;
}

void ParentFinder::addWaitingForParent(MessageItem *mi)
{
    if (!mi->inReplyToIdMD5().isEmpty() && !isWaitingForParent(mi)) {
        mMessagesByInReplyToId.insert(mi->inReplyToIdMD5(), mi);
    }
}

void ParentFinder::removeWaitingForParent(MessageItem *mi)
{
    if (!mi->inReplyToIdMD5().isEmpty()) {
        mMessagesByInReplyToId.remove(mi->inReplyToIdMD5(), mi);
    }
}

bool ParentFinder::isWaitingForParent(MessageItem *mi) const
{
    return mMessagesByInReplyToId.contains(mi->inReplyToIdMD5(), mi);
}

QList<MessageItem *> ParentFinder::messagesWaitingFor(const MessageItem *parent) const
{
    if (mMessagesByInReplyToId.isEmpty()) { // likely
        return {};
    }
    return mMessagesByInReplyToId.values(parent->messageIdMD5());
}

void ParentFinder::clear()
{
    mMessagesById.clear();
    mMessagesByInReplyToId.clear();
    mMessagesByReferencesId.clear();
    mMessagesBySubject.clear();
}
