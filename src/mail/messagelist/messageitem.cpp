/******************************************************************************
 *
 *  SPDX-FileCopyrightText: 2008 Szymon Tomasz Stefanek <pragma@kvirc.net>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 *******************************************************************************/

#include "messageitem.h"

#include "model.h"

#include <algorithm>
#include <tuple>

#include <KLocalizedString>

using namespace Qt::Literals::StringLiterals;
using namespace MessageList;

namespace
{
// Threads are sorted by their most recent message.
bool firstGreaterOrEqual(MessageItem *first, MessageItem *second)
{
    if (first->maxDate() < second->maxDate()) {
        return false;
    }
    if (first->maxDate() == second->maxDate()) {
        return first->itemId() >= second->itemId();
    }
    return true;
}
}

MessageItem::MessageItem(Type type)
    : mType(type)
{
}

MessageItem::~MessageItem()
{
    killAllChildItems();

    if (mParent) {
        mParent->childItemDead(this);
    }
}

MessageItem *MessageItem::childItem(int idx) const
{
    if (idx < 0 || idx >= childItemCount()) {
        return nullptr;
    }
    return mChildItems[idx].get();
}

MessageItem *MessageItem::firstChildItem() const
{
    return childItem(0);
}

int MessageItem::childItemCount() const
{
    return int(mChildItems.size());
}

int MessageItem::indexOfChildItem(MessageItem *child) const
{
    const int count = childItemCount();
    if (count == 0) {
        return -1;
    }

    int idx = guessedIndex(child);
    if (idx >= 0 && idx < count && mChildItems[idx].get() == child) {
        return idx; // good guess
    }

    // We had a guess but it's out-of-date. Let's use the old guess as our
    // starting point and search in both directions from it. It's more likely we
    // will find the new position by going from the old guess rather than scanning
    // the list from the beginning. The worst case scenario is equal to not having
    // any guess at all.
    const int guess = std::clamp(idx, 0, count - 1);
    idx = -1;
    for (int distance = 0; distance < count; ++distance) {
        if (guess + distance < count && mChildItems[guess + distance].get() == child) {
            idx = guess + distance;
            break;
        }
        if (guess - distance >= 0 && mChildItems[guess - distance].get() == child) {
            idx = guess - distance;
            break;
        }
    }

    if (idx >= 0) {
        rememberIndex(child, idx);
    }
    return idx;
}

// Threads are inserted at the front of the root, newest first, and replies at the end of their
// thread. The index of a top level item is therefore remembered from the end of the list, where
// it doesn't change when newer threads are inserted.
void MessageItem::rememberIndex(MessageItem *child, int idx) const
{
    child->mThisItemIndexGuess = (mType == InvisibleRoot) ? childItemCount() - 1 - idx : idx;
}

int MessageItem::guessedIndex(const MessageItem *child) const
{
    return (mType == InvisibleRoot) ? childItemCount() - 1 - child->mThisItemIndexGuess : child->mThisItemIndexGuess;
}

bool MessageItem::recomputeMaxDate()
{
    time_t newMaxDate = mDate;

    for (const auto &child : mChildItems) {
        newMaxDate = std::max(newMaxDate, child->mMaxDate);
    }

    if (newMaxDate != mMaxDate) {
        setMaxDate(newMaxDate);
        return true;
    }
    return false;
}

MessageItem::Type MessageItem::type() const
{
    return mType;
}

bool MessageItem::isViewable() const
{
    return mIsViewable;
}

bool MessageItem::hasAncestor(const MessageItem *it) const
{
    return mParent ? (mParent == it ? true : mParent->hasAncestor(it)) : false;
}

void MessageItem::setViewable(Model *model, bool bViewable)
{
    if (mIsViewable == bViewable) {
        return;
    }

    if (mChildItems.empty()) {
        mIsViewable = bViewable;
        return;
    }

    // The Model reports no children for items that aren't viewable.
    if (bViewable) {
        if (model) {
            model->beginInsertRows(model->index(this, 0), 0, childItemCount() - 1);
        }
        mIsViewable = true;
        if (model) {
            model->endInsertRows();
        }

        for (const auto &child : mChildItems) {
            child->setViewable(model, bViewable);
        }
    } else {
        for (const auto &child : mChildItems) {
            child->setViewable(model, bViewable);
        }

        if (model) {
            model->beginRemoveRows(model->index(this, 0), 0, childItemCount() - 1);
        }
        mIsViewable = false;
        if (model) {
            model->endRemoveRows();
        }
    }
}

void MessageItem::killAllChildItems()
{
    // The whole subtree goes away: the children don't need to detach themselves.
    for (const auto &child : mChildItems) {
        child->mParent = nullptr;
        child->mIsAttached = false;
    }
    mChildItems.clear();
    mUnreadCount = int(mIsUnread);
    mThreadSendersDirty = true;
}

MessageItem *MessageItem::parent() const
{
    return mParent;
}

void MessageItem::setParent(MessageItem *pParent)
{
    mParent = pParent;
}

const Akonadi::MessageStatus &MessageItem::status() const
{
    return mStatus;
}

void MessageItem::setStatus(Akonadi::MessageStatus status)
{
    const bool isUnread = mType == Message && !status.isRead();
    const int unreadDelta = int(isUnread) - int(mIsUnread);
    mStatus = status;
    mIsUnread = isUnread;
    if (unreadDelta != 0) {
        mUnreadCount += unreadDelta;
        subtreeChanged(unreadDelta);
    }
}

time_t MessageItem::date() const
{
    return mDate;
}

void MessageItem::setDate(time_t date)
{
    mDate = date;
}

time_t MessageItem::maxDate() const
{
    return mMaxDate;
}

void MessageItem::setMaxDate(time_t date)
{
    mMaxDate = date;
}

void MessageList::MessageItem::setItemId(qint64 id)
{
    mItemId = id;
}

qint64 MessageList::MessageItem::itemId() const
{
    return mItemId;
}

const QString &MessageItem::sender() const
{
    return mSender;
}

void MessageItem::setSender(const QString &sender)
{
    mSender = sender;
    mThreadSendersDirty = true;
    subtreeChanged(0);
}

int MessageItem::unreadDescendantCount() const
{
    return mUnreadCount - int(mIsUnread);
}

const QStringList &MessageItem::threadSenders() const
{
    if (mThreadSendersDirty) {
        mThreadSenders.clear();
        if (!mSender.isEmpty()) {
            mThreadSenders.append(mSender);
        }
        for (const auto &child : mChildItems) {
            for (const auto &sender : child->threadSenders()) {
                if (!mThreadSenders.contains(sender)) {
                    mThreadSenders.append(sender);
                }
            }
        }
        mThreadSendersDirty = false;
    }
    return mThreadSenders;
}

int MessageItem::appendChildItem(Model *model, MessageItem *child)
{
    const int idx = childItemCount();
    childAttached(child);
    if (mIsViewable && model) {
        model->beginInsertRows(model->index(this, 0), idx, idx);
    }
    mChildItems.emplace_back(child);
    rememberIndex(child, idx);
    if (mIsViewable) {
        if (model) {
            model->endInsertRows();
        }
        child->setViewable(model, true);
        if (model) {
            model->threadSummaryChanged(this);
        }
    }
    return idx;
}

void MessageItem::takeChildItem(Model *model, MessageItem *child)
{
    const int idx = indexOfChildItem(child);
    if (idx < 0) {
        return; // Aaargh... not our child ?
    }

    if (mIsViewable) {
        child->setViewable(model, false);
    }
    childDetached(child);
    if (mIsViewable && model) {
        model->beginRemoveRows(model->index(this, 0), idx, idx);
    }
    child->setParent(nullptr);
    std::ignore = mChildItems[idx].release();
    mChildItems.erase(mChildItems.begin() + idx);
    if (mIsViewable && model) {
        model->endRemoveRows();
        model->threadSummaryChanged(this);
    }
}

void MessageItem::childItemDead(MessageItem *child)
{
    // A child is deleted while still attached: forget it without deleting it again.
    const int idx = indexOfChildItem(child);
    Q_ASSERT(idx >= 0);
    childDetached(child);
    std::ignore = mChildItems[idx].release();
    mChildItems.erase(mChildItems.begin() + idx);
}

void MessageItem::childAttached(MessageItem *child)
{
    Q_ASSERT(!child->mIsAttached);
    child->mIsAttached = true;
    mUnreadCount += child->mUnreadCount;
    mThreadSendersDirty = true;
    subtreeChanged(child->mUnreadCount);
}

void MessageItem::childDetached(MessageItem *child)
{
    Q_ASSERT(child->mIsAttached);
    child->mIsAttached = false;
    mUnreadCount -= child->mUnreadCount;
    mThreadSendersDirty = true;
    subtreeChanged(-child->mUnreadCount);
}

void MessageItem::subtreeChanged(int unreadDelta)
{
    for (const MessageItem *item = this; item->mIsAttached;) {
        MessageItem *const parent = item->mParent;
        parent->mUnreadCount += unreadDelta;
        parent->mThreadSendersDirty = true;
        item = parent;
    }
}

MD5Hash MessageItem::messageIdMD5() const
{
    return mMessageIdMD5;
}

void MessageItem::setMessageIdMD5(MD5Hash md5)
{
    mMessageIdMD5 = md5;
}

MD5Hash MessageItem::inReplyToIdMD5() const
{
    return mInReplyToIdMD5;
}

void MessageItem::setInReplyToIdMD5(MD5Hash md5)
{
    mInReplyToIdMD5 = md5;
}

MD5Hash MessageItem::referencesIdMD5() const
{
    return mReferencesIdMD5;
}

void MessageItem::setReferencesIdMD5(MD5Hash md5)
{
    mReferencesIdMD5 = md5;
}

void MessageItem::setSubjectIsPrefixed(bool subjectIsPrefixed)
{
    mSubjectIsPrefixed = subjectIsPrefixed;
}

bool MessageItem::subjectIsPrefixed() const
{
    return mSubjectIsPrefixed;
}

MD5Hash MessageItem::strippedSubjectMD5() const
{
    return mStrippedSubjectMD5;
}

void MessageItem::setStrippedSubjectMD5(MD5Hash md5)
{
    mStrippedSubjectMD5 = md5;
}

MessageItem::ThreadingStatus MessageItem::threadingStatus() const
{
    return mThreadingStatus;
}

void MessageItem::setThreadingStatus(ThreadingStatus threadingStatus)
{
    mThreadingStatus = threadingStatus;
}

Akonadi::Item MessageList::MessageItem::akonadiItem() const
{
    return mAkonadiItem;
}

void MessageList::MessageItem::setAkonadiItem(const Akonadi::Item &item)
{
    mAkonadiItem = item;
}

MessageItem *MessageItem::topmostMessage()
{
    if (!parent()) {
        return this;
    }
    if (parent()->type() == Message) {
        return parent()->topmostMessage();
    }
    return this;
}

int MessageItem::insertChildItem(Model *model, MessageItem *child, bool ascending)
{
    const int cnt = childItemCount();
    if (cnt < 1) {
        return appendChildItem(model, child);
    }

    int idx;
    MessageItem *pivot;

    if (ascending) {
        pivot = mChildItems[cnt - 1].get();

        if (firstGreaterOrEqual(child, pivot)) {
            return appendChildItem(model, child); // this is very likely in date based comparisons
        }

        // Binary search based insertion
        int l = 0;
        int h = cnt - 1;

        for (;;) {
            idx = (l + h) / 2;
            pivot = mChildItems[idx].get();
            if (firstGreaterOrEqual(pivot, child)) {
                if (l < h) {
                    h = idx - 1;
                } else {
                    break;
                }
            } else {
                if (l < h) {
                    l = idx + 1;
                } else {
                    idx++;
                    break;
                }
            }
        }
    } else {
        pivot = mChildItems[0].get();
        if (firstGreaterOrEqual(child, pivot)) {
            idx = 0; // this is very likely in date based comparisons
        } else {
            // Binary search based insertion
            int l = 0;
            int h = cnt - 1;

            for (;;) {
                idx = (l + h) / 2;
                pivot = mChildItems[idx].get();
                if (firstGreaterOrEqual(child, pivot)) {
                    if (l < h) {
                        h = idx - 1;
                    } else {
                        break;
                    }
                } else {
                    if (l < h) {
                        l = idx + 1;
                    } else {
                        idx++;
                        break;
                    }
                }
            }
        }
    }

    Q_ASSERT(idx >= 0);
    Q_ASSERT(idx <= cnt);

    childAttached(child);
    if (mIsViewable && model) {
        model->beginInsertRows(model->index(this, 0), idx, idx);
    }

    mChildItems.insert(mChildItems.begin() + idx, std::unique_ptr<MessageItem>(child));
    rememberIndex(child, idx);
    if (mIsViewable) {
        if (model) {
            model->endInsertRows();
        }
        child->setViewable(model, true);
        if (model) {
            model->threadSummaryChanged(this);
        }
    }

    return idx;
}

bool MessageItem::childItemNeedsReSorting(MessageItem *child, bool ascending)
{
    const int idx = indexOfChildItem(child);

    if (idx > 0) {
        MessageItem *prev = mChildItems[idx - 1].get();
        if (ascending) {
            // child must be greater or equal to the previous item
            if (!firstGreaterOrEqual(child, prev)) {
                return true; // wrong order: needs re-sorting
            }
        } else {
            // previous must be greater or equal to the child item
            if (!firstGreaterOrEqual(prev, child)) {
                return true; // wrong order: needs re-sorting
            }
        }
    }

    if (idx < (childItemCount() - 1)) {
        MessageItem *next = mChildItems[idx + 1].get();
        if (ascending) {
            // next must be greater or equal to child
            if (!firstGreaterOrEqual(next, child)) {
                return true; // wrong order: needs re-sorting
            }
        } else {
            // child must be greater or equal to next
            if (!firstGreaterOrEqual(child, next)) {
                return true; // wrong order: needs re-sorting
            }
        }
    }

    return false;
}
