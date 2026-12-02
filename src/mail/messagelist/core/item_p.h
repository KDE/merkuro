/******************************************************************************
 *
 *  SPDX-FileCopyrightText: 2008 Szymon Tomasz Stefanek <pragma@kvirc.net>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 *******************************************************************************/

#pragma once

#include "core/item.h"
#include "core/model.h"

// See the MessageList::ItemPrivate::insertChildItem() function below for an explanation of this macro.
#if __GNUC__ >= 3 // krazy:exclude=cpp
#define GCC_DONT_INLINE_THIS __attribute__((noinline))
#else
#define GCC_DONT_INLINE_THIS
#endif

namespace MessageList
{
namespace Core
{
class ItemPrivate
{
public:
    explicit ItemPrivate(Item *owner)
        : q(owner)
        , mChildItems(nullptr)
        , mParent(nullptr)
        , mThisItemIndexGuess(0)
        , mIsViewable(false)
        , mIsAttached(false)
        , mIsUnread(false)
        , mThreadSendersDirty(true)
    {
    }

    virtual ~ItemPrivate() = default;

    /**
     * Implements "in the middle" insertions of child items.
     * The template argument class must export a static inline bool firstGreaterOrEqual( Item *, Item * )
     * function which must return true when the first parameter item is considered to be greater
     * or equal to the second parameter item and false otherwise.
     *
     * The insertion function *IS* our very bottleneck on flat views
     * (when there are items with a lot of children). This is somewhat pathological...
     * beside the binary search based insertion sort we actually can only do "statement level" optimization.
     * I've found no better algorithms so far. If someone has a clever idea, please write to pragma
     * at kvirc dot net :)
     *
     * GCC_DONT_INLINE_THIS is a macro defined above to __attribute__((noinline))
     * if the current compiler is gcc. Without this attribute gcc attempts to inline THIS
     * function inside the callers. The problem is that while inlining this function
     * it doesn't inline the INNER comparison functions (which we _WANT_ to be inlined)
     * because they would make the caller function too big.
     *
     * This is what gcc reports with -Winline:
     *
     * /home/pragma/kmail-soc/kmail/messagelistview/item.h:352: warning: inlining failed in call to
     *   'static bool MessageList::ItemSubjectComparator::firstGreaterOrEqual(MessageList::Item*, MessageList::Item*)':
     *    --param large-function-growth limit reached while inlining the caller
     * /home/pragma/kmail-soc/kmail/messagelistview/model.cpp:239: warning: called from here
     *
     * The comparison functions then appear in the symbol table:
     *
     * etherea kmail # nm /usr/kde/4.0/lib/libkmailprivate.so | grep Comparator
     * 00000000005d2c10 W _ZN5KMail15MessageList18ItemDateComparator19firstGreaterOrEqualEPNS0_4ItemES3_
     * 00000000005d2cb0 W _ZN5KMail15MessageList20ItemSenderComparator19firstGreaterOrEqualEPNS0_4ItemES3_
     * 00000000005d2c50 W _ZN5KMail15MessageList21ItemSubjectComparator19firstGreaterOrEqualEPNS0_4ItemES3_
     * ...
     *
     * With this attribute, instead, gcc doesn't complain at all and the inner comparisons
     * *seem* to be inlined correctly (there is no sign of them in the symbol table).
     */
    template<class ItemComparator, bool bAscending>
    int GCC_DONT_INLINE_THIS insertChildItem(Model *model, Item *child)
    {
        if (!mChildItems) {
            return q->appendChildItem(model, child);
        }

        int cnt = mChildItems->count();
        if (cnt < 1) {
            return q->appendChildItem(model, child);
        }

        int idx;
        Item *pivot;

        if (bAscending) {
            pivot = mChildItems->at(cnt - 1);

            if (ItemComparator::firstGreaterOrEqual(child, pivot)) { // gcc: <-- inline this instead, thnx
                return q->appendChildItem(model, child); // this is very likely in date based comparisons (FIXME: not in other ones)
            }

            // Binary search based insertion
            int l = 0;
            int h = cnt - 1;

            for (;;) {
                idx = (l + h) / 2;
                pivot = mChildItems->at(idx);
                if (ItemComparator::firstGreaterOrEqual(pivot, child)) { // gcc: <-- inline this instead, thnx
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
            if (ItemComparator::firstGreaterOrEqual(child, pivot)) { // gcc: <-- inline this instead, thnx
                idx = 0; // this is very likely in date based comparisons (FIXME: not in other ones)
            } else {
                // Binary search based insertion
                int l = 0;
                int h = cnt - 1;

                for (;;) {
                    idx = (l + h) / 2;
                    pivot = mChildItems->at(idx);
                    if (ItemComparator::firstGreaterOrEqual(child, pivot)) { // gcc: <-- inline this instead, thnx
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
            model->beginInsertRows(model->index(q, 0), idx, idx); // BLEAH :D
        }

        mChildItems->insert(idx, child);
        child->setIndexGuess(idx);
        if (mIsViewable) {
            if (model) {
                model->endInsertRows(); // BLEAH :D
            }
            child->setViewable(model, true);
        }

        return idx;
    }

    /**
     * Checks if the specified child item is actually in the wrong
     * position in the child list and returns true in that case.
     * Returns false if the item is already in the right position
     * and no re-sorting is needed.
     */
    template<class ItemComparator, bool bAscending>
    bool childItemNeedsReSorting(Item *child)
    {
        if (!mChildItems) {
            return false; // not my child! (ugh... should assert ?)
        }

        const int idx = q->indexOfChildItem(child);

        if (idx > 0) {
            Item *prev = mChildItems->at(idx - 1);
            if (bAscending) {
                // child must be greater or equal to the previous item
                if (!ItemComparator::firstGreaterOrEqual(child, prev)) {
                    return true; // wrong order: needs re-sorting
                }
            } else {
                // previous must be greater or equal to the child item
                if (!ItemComparator::firstGreaterOrEqual(prev, child)) {
                    return true; // wrong order: needs re-sorting
                }
            }
        }

        if (idx < (mChildItems->count() - 1)) {
            Item *next = mChildItems->at(idx + 1);
            if (bAscending) {
                // next must be greater or equal to child
                if (!ItemComparator::firstGreaterOrEqual(next, child)) {
                    return true; // wrong order: needs re-sorting
                }
            } else {
                // child must be greater or equal to next
                if (!ItemComparator::firstGreaterOrEqual(child, next)) {
                    return true; // wrong order: needs re-sorting
                }
            }
        }

        return false;
    }

    /**
     * Internal handler for managing the children list.
     */
    void childItemDead(Item *child);

    /**
     * Must be called right before \a child is inserted in the children list.
     * Adds the unread messages of the child subtree to this item and its ancestors.
     */
    void childAttached(Item *child);

    /**
     * Must be called right before \a child is removed from the children list.
     */
    void childDetached(Item *child);

    /**
     * Adds \a unreadDelta to the unread count of this item and of all its attached ancestors,
     * and invalidates their cached senders.
     */
    void subtreeChanged(int unreadDelta);

    Item *const q;

    QList<Item *> *mChildItems; ///< List of children, may be 0
    Item *mParent = nullptr; ///< The parent view item
    time_t mMaxDate; ///< The maximum date in the subtree
    time_t mDate; ///< The date of the message (or group date)
    qint64 mItemId; ///< The Akonadi item id
    QString mSender; ///< The sender of the message
    mutable QStringList mThreadSenders; ///< Cache for Item::threadSenders()
    int mUnreadCount = 0; ///< The number of unread messages in the subtree, including this item
    Akonadi::MessageStatus mStatus; ///< The status of the message (may be extended to groups in the future)
    int mThisItemIndexGuess; ///< The guess for the index in the parent's child list
    Item::Type mType : 4; ///< The type of this item
    bool mIsViewable : 1; ///< Is this item attached to the viewable root ?
    bool mIsAttached : 1; ///< Is this item in the children list of its parent ?
    bool mIsUnread : 1; ///< Whether this item is an unread message, counted in mUnreadCount
    mutable bool mThreadSendersDirty : 1; ///< Whether mThreadSenders must be recomputed
};

/**
 * A helper class used with MessageList::Item::childItemNeedsReSorting() and
 * MessageList::Item::insertChildItem().
 */
class ItemMaxDateComparator
{
public:
    static inline bool firstGreaterOrEqual(Item *first, Item *second)
    {
        if (first->maxDate() < second->maxDate()) {
            return false;
        }
        if (first->maxDate() == second->maxDate()) {
            return first->itemId() >= second->itemId();
        }
        return true;
    }
};

} // namespace Core
} // namespace MessageList
