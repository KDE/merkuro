/******************************************************************************
 *
 *  SPDX-FileCopyrightText: 2008 Szymon Tomasz Stefanek <pragma@kvirc.net>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 *******************************************************************************/

#include "messageitem.h"

#include "model.h"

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

QList<MessageItem *> *MessageItem::childItems() const
{
    return mChildItems;
}

MessageItem *MessageItem::childItem(int idx) const
{
    if (idx < 0) {
        return nullptr;
    }
    if (!mChildItems) {
        return nullptr;
    }
    if (mChildItems->count() <= idx) {
        return nullptr;
    }
    return mChildItems->at(idx);
}

MessageItem *MessageItem::firstChildItem() const
{
    return mChildItems ? (mChildItems->count() > 0 ? mChildItems->at(0) : nullptr) : nullptr;
}

int MessageItem::childItemCount() const
{
    return mChildItems ? mChildItems->count() : 0;
}

int MessageItem::indexOfChildItem(MessageItem *child) const
{
    if (!mChildItems) {
        return -1;
    }
    int idx = child->mThisItemIndexGuess;
    if (idx < mChildItems->count() && mChildItems->at(idx) == child) {
        return idx; // good guess
    }

    // We had a guess but it's out-of-date. Let's use the old guess as our
    // starting point and search in both directions from it. It's more likely we
    // will find the new position by going from the old guess rather than scanning
    // the list from the beginning. The worst case scenario is equal to not having
    // any guess at all.
    if (idx > 0 && idx < mChildItems->count()) {
        const auto begin = mChildItems->cbegin();
        const auto end = mChildItems->cend();
        auto fwdIt = begin + idx;
        auto bwdIt = fwdIt;

        idx = -1; // invalidate idx so it's -1 in case we fail to find the item
        while (fwdIt != end || bwdIt != end) {
            if (fwdIt != end) {
                if (++fwdIt != end && (*fwdIt) == child) {
                    idx = std::distance(begin, fwdIt);
                    break;
                }
            }
            if (bwdIt != end) { // sic!
                Q_ASSERT(bwdIt != begin);
                if ((*--bwdIt) == child) {
                    idx = std::distance(begin, bwdIt);
                    break;
                }
                if (bwdIt == begin) {
                    // invalidate the iterator if we just checked the first item
                    bwdIt = end;
                }
            }
        }
    } else {
        idx = mChildItems->indexOf(child);
    }

    if (idx >= 0) {
        Q_ASSERT(mChildItems->at(idx) == child); // make sure the above algorithm works
        child->mThisItemIndexGuess = idx;
    }
    return idx;
}

void MessageItem::setIndexGuess(int index)
{
    mThisItemIndexGuess = index;
}

bool MessageItem::recomputeMaxDate()
{
    time_t newMaxDate = mDate;

    if (mChildItems) {
        for (auto child : std::as_const(*mChildItems)) {
            if (child->mMaxDate > newMaxDate) {
                newMaxDate = child->mMaxDate;
            }
        }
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

    if (!mChildItems) {
        mIsViewable = bViewable;
        return;
    }

    if (mChildItems->isEmpty()) {
        mIsViewable = bViewable;
        return;
    }

    if (bViewable) {
        if (model) {
            // fake having no children, for a second
            QList<MessageItem *> *tmp = mChildItems;
            mChildItems = nullptr;
            // qDebug("BEGIN INSERT ROWS FOR PARENT %x: from %d to %d, (will) have %d children",this,0,tmp->count()-1,tmp->count());
            model->beginInsertRows(model->index(this, 0), 0, tmp->count() - 1);
            mChildItems = tmp;
            mIsViewable = true;
            model->endInsertRows();
        } else {
            mIsViewable = true;
        }

        for (const auto child : std::as_const(*mChildItems)) {
            child->setViewable(model, bViewable);
        }
    } else {
        for (const auto child : std::as_const(*mChildItems)) {
            child->setViewable(model, bViewable);
        }

        // It seems that we can avoid removing child items here since the parent has been removed: this is a hack tough
        // and should check if Qt4 still supports it in the next (hopefully largely fixed) release

        if (model) {
            // fake having no children, for a second
            model->beginRemoveRows(model->index(this, 0), 0, mChildItems->count() - 1);
            QList<MessageItem *> *tmp = mChildItems;
            mChildItems = nullptr;
            mIsViewable = false;
            model->endRemoveRows();
            mChildItems = tmp;
        } else {
            mIsViewable = false;
        }
    }
}

void MessageItem::killAllChildItems()
{
    if (!mChildItems) {
        return;
    }

    while (!mChildItems->isEmpty()) {
        delete mChildItems->first(); // this will call childDead() which will remove the child from the list
    }

    delete mChildItems;
    mChildItems = nullptr;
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
        if (mChildItems) {
            for (const auto child : std::as_const(*mChildItems)) {
                for (const auto &sender : child->threadSenders()) {
                    if (!mThreadSenders.contains(sender)) {
                        mThreadSenders.append(sender);
                    }
                }
            }
        }
        mThreadSendersDirty = false;
    }
    return mThreadSenders;
}

int MessageItem::appendChildItem(Model *model, MessageItem *child)
{
    if (!mChildItems) {
        mChildItems = new QList<MessageItem *>();
    }
    const int idx = mChildItems->count();
    childAttached(child);
    if (mIsViewable) {
        if (model) {
            model->beginInsertRows(model->index(this, 0), idx, idx); // THIS IS EXTREMELY UGLY, BUT IT'S THE ONLY POSSIBLE WAY WITH QT4 AT THE TIME OF WRITING
        }
        mChildItems->append(child);
        child->setIndexGuess(idx);
        if (model) {
            model->endInsertRows(); // THIS IS EXTREMELY UGLY, BUT IT'S THE ONLY POSSIBLE WAY WITH QT4 AT THE TIME OF WRITING
        }
        child->setViewable(model, true);
    } else {
        mChildItems->append(child);
        child->setIndexGuess(idx);
    }
    return idx;
}

void MessageItem::takeChildItem(Model *model, MessageItem *child)
{
    if (!mChildItems) {
        return; // Ugh... not our child ?
    }

    if (!mIsViewable) {
        // qDebug("TAKING NON VIEWABLE CHILD ITEM %x",child);
        // We can highly optimize this case
        childDetached(child);
        mChildItems->removeOne(child);
        child->setParent(nullptr);
        return;
    }

    const int idx = indexOfChildItem(child);
    if (idx < 0) {
        return; // Aaargh... not our child ?
    }

    child->setViewable(model, false);
    childDetached(child);
    if (model) {
        model->beginRemoveRows(model->index(this, 0), idx, idx);
    }
    child->setParent(nullptr);
    mChildItems->removeAt(idx);
    if (model) {
        model->endRemoveRows();
    }
}

void MessageItem::childItemDead(MessageItem *child)
{
    // mChildItems MUST be non zero here, if it's not then it's a bug in THIS FILE
    childDetached(child);
    mChildItems->removeOne(child); // since we always have ONE (if we not, it's a bug)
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
    if (!mChildItems) {
        return appendChildItem(model, child);
    }

    int cnt = mChildItems->count();
    if (cnt < 1) {
        return appendChildItem(model, child);
    }

    int idx;
    MessageItem *pivot;

    if (ascending) {
        pivot = mChildItems->at(cnt - 1);

        if (firstGreaterOrEqual(child, pivot)) {
            return appendChildItem(model, child); // this is very likely in date based comparisons
        }

        // Binary search based insertion
        int l = 0;
        int h = cnt - 1;

        for (;;) {
            idx = (l + h) / 2;
            pivot = mChildItems->at(idx);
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
        pivot = mChildItems->at(0);
        if (firstGreaterOrEqual(child, pivot)) {
            idx = 0; // this is very likely in date based comparisons
        } else {
            // Binary search based insertion
            int l = 0;
            int h = cnt - 1;

            for (;;) {
                idx = (l + h) / 2;
                pivot = mChildItems->at(idx);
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
    Q_ASSERT(idx <= mChildItems->count());

    childAttached(child);
    if (mIsViewable && model) {
        model->beginInsertRows(model->index(this, 0), idx, idx);
    }

    mChildItems->insert(idx, child);
    child->setIndexGuess(idx);
    if (mIsViewable) {
        if (model) {
            model->endInsertRows();
        }
        child->setViewable(model, true);
    }

    return idx;
}

bool MessageItem::childItemNeedsReSorting(MessageItem *child, bool ascending)
{
    if (!mChildItems) {
        return false; // not my child! (ugh... should assert ?)
    }

    const int idx = indexOfChildItem(child);

    if (idx > 0) {
        MessageItem *prev = mChildItems->at(idx - 1);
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

    if (idx < (mChildItems->count() - 1)) {
        MessageItem *next = mChildItems->at(idx + 1);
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
