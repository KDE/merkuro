/*!****************************************************************************
 *
 *  SPDX-FileCopyrightText: 2008 Szymon Tomasz Stefanek <pragma@kvirc.net>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 *******************************************************************************/

#pragma once

#include <memory>
#include <vector>

#include <ctime> // for time_t

#include "md5hash.h"

#include <Akonadi/Item>
#include <Akonadi/MessageStatus>

#include <QString>
#include <QStringList>

namespace MessageList
{
class Model;

/*!
 * A message in the tree of MessageList::Model, or its invisible root.
 */
class MessageItem
{
    friend class Model;
    friend class ModelPrivate;

public:
    /*!
     * \value Message
     * \value InvisibleRoot The root of the tree, there is only one per Model.
     */
    enum Type : uint8_t {
        Message,
        InvisibleRoot
    };

    enum ThreadingStatus {
        PerfectParentFound, ///< this message found a perfect parent to attach to
        ImperfectParentFound, ///< this message found an imperfect parent to attach to (might be fixed later)
        ParentMissing, ///< this message might belong to a thread but its parent is actually missing
        NonThreadable ///< this message does not look as being threadable
    };

    explicit MessageItem(Type type = Message);
    ~MessageItem();

    /*!
     * \brief Returns the type of this item. The Type can be set only in the constructor.
     * \return The type of this item.
     */
    [[nodiscard]] Type type() const;

    /*!
     * \brief Is this item attached to the viewable root ?
     * \return True if item is viewable.
     */
    [[nodiscard]] bool isViewable() const;

    /*!
     * \brief Return true if MessageItem pointed by it is an ancestor of this item (that is,
     * if it is its parent, parent of its parent, parent of its parent of its parent etc...
     * \param it The item to check.
     * \return True if it is an ancestor.
     */
    [[nodiscard]] bool hasAncestor(const MessageItem *it) const;

    /*!
     * \brief Makes this item viewable, that is, notifies its existence to any listener
     * attached to the "rowsInserted()" signal, most notably the views.
     *
     * This will also make all the children viewable.
     * \param model The model.
     * \param bViewable Whether the item should be viewable.
     */
    void setViewable(Model *model, bool bViewable);

    /*!
     * \brief Returns the child item at position idx or 0 if idx is out of the allowable range.
     * \param idx The index of the child item.
     * \return The child item at the given index or nullptr.
     */
    [[nodiscard]] MessageItem *childItem(int idx) const;

    /*!
     * Returns the first child item, if any.
     */
    [[nodiscard]] MessageItem *firstChildItem() const;

    /*!
     * Returns the number of children of this MessageItem.
     */
    [[nodiscard]] int childItemCount() const;

    /*!
     * Returns the actual index of the child MessageItem item or -1 if
     * item is not a child of this MessageItem.
     */
    int indexOfChildItem(MessageItem *item) const;

    /*!
     * Sets the cached guess for the index of this item in the parent's child list.
     *
     * This is used to speed up the index lookup with the following algorithm:
     * Ask the parent if this item is at the position specified by index guess (this costs ~O(1)).
     * If the position matches we have finished, if it doesn't then perform
     * a linear search via indexOfChildItem() (which costs ~O(n)).
     */
    void setIndexGuess(int index);

    /*!
     * Returns the parent MessageItem in the tree, or 0 if this item isn't attached to the tree.
     * Please note that even if this item has a non-zero parent, it can be still non viewable.
     * That is: the topmost parent of this item may be not attached to the viewable root.
     */
    [[nodiscard]] MessageItem *parent() const;

    /*!
     * Sets the parent for this item. You should also take care of inserting
     * this item in the parent's child list.
     */
    void setParent(MessageItem *pParent);

    /*!
     * Returns the status associated to this MessageItem.
     */
    const Akonadi::MessageStatus &status() const;

    /*!
     * Sets the status associated to this MessageItem.
     */
    void setStatus(Akonadi::MessageStatus status);

    /*!
     * Returns the date of this item
     */
    time_t date() const;

    /*!
     * Sets the date of this item
     */
    void setDate(time_t date);

    /*!
     * Returns the maximum date in the subtree originating from this item.
     * This is kept up-to-date by MessageList::Model.
     */
    time_t maxDate() const;

    /*!
     * Sets the maximum date in the subtree originating from this item.
     */
    void setMaxDate(time_t date);

    /*!
     * Recompute the maximum date from the current children list.
     * Return true if the current max date changed and false otherwise.
     */
    bool recomputeMaxDate();

    void setItemId(qint64 id);
    [[nodiscard]] qint64 itemId() const;

    [[nodiscard]] const QString &sender() const;
    void setSender(const QString &sender);

    /*!
     * Returns the number of unread messages below this item, not counting the item itself.
     * It is kept up to date when messages are attached, detached or change their status.
     */
    [[nodiscard]] int unreadDescendantCount() const;

    /*!
     * Returns the distinct senders of this item and of the items below it, in tree order.
     * The list is cached and computed again only after the subtree changed.
     */
    [[nodiscard]] const QStringList &threadSenders() const;

    /*!
     * Appends \a child to the children of this item, which takes ownership of it.
     * \a model is notified of the new row when this item is viewable.
     */
    int appendChildItem(Model *model, MessageItem *child);

    /*!
     * Removes \a child from the children of this item without deleting it: the caller
     * takes ownership of it. \a model is notified of the removed row when this item is viewable.
     */
    void takeChildItem(Model *model, MessageItem *child);

    /*!
     * Kills all the child items without emitting any signal, recursively.
     * It should be used only when MessageList::Model is reset() afterwards.
     */
    void killAllChildItems();

    [[nodiscard]] MD5Hash messageIdMD5() const;
    void setMessageIdMD5(MD5Hash md5);

    [[nodiscard]] MD5Hash inReplyToIdMD5() const;
    void setInReplyToIdMD5(MD5Hash md5);

    [[nodiscard]] MD5Hash referencesIdMD5() const;
    void setReferencesIdMD5(MD5Hash md5);

    void setSubjectIsPrefixed(bool subjectIsPrefixed);
    [[nodiscard]] bool subjectIsPrefixed() const;

    [[nodiscard]] MD5Hash strippedSubjectMD5() const;
    void setStrippedSubjectMD5(MD5Hash md5);

    [[nodiscard]] ThreadingStatus threadingStatus() const;
    void setThreadingStatus(ThreadingStatus threadingStatus);

    [[nodiscard]] Akonadi::Item akonadiItem() const;
    void setAkonadiItem(const Akonadi::Item &item);

    [[nodiscard]] MessageItem *topmostMessage();

    /*!
     * Inserts \a child in the children of this item, which takes ownership of it. The children are
     * sorted by the date of their most recent message, oldest first if \a ascending is true.
     */
    int insertChildItem(Model *model, MessageItem *child, bool ascending);

    /*!
     * Returns true if \a child isn't at the right position anymore in the children sorted
     * as by insertChildItem(), for example because a newer reply was added below it.
     */
    [[nodiscard]] bool childItemNeedsReSorting(MessageItem *child, bool ascending);

private:
    void childItemDead(MessageItem *child);

    /*!
     * Must be called right before \a child is added to or removed from the children list.
     */
    void childAttached(MessageItem *child);
    void childDetached(MessageItem *child);

    /*!
     * Updates the unread count and the cached senders of the attached ancestors.
     */
    void subtreeChanged(int unreadDelta);

    std::vector<std::unique_ptr<MessageItem>> mChildItems;
    MessageItem *mParent = nullptr;
    time_t mMaxDate = 0; // The maximum date in the subtree
    time_t mDate = 0;
    qint64 mItemId = 0;
    QString mSender;
    mutable QStringList mThreadSenders;
    int mUnreadCount = 0; // Including this item
    Akonadi::MessageStatus mStatus;
    int mThisItemIndexGuess = 0; ///< The guess for the index in the parent's child list
    const Type mType;
    bool mIsViewable : 1 = false; ///< Is this item attached to the viewable root ?
    bool mIsAttached : 1 = false; ///< Is this item in the children list of its parent ?
    bool mIsUnread : 1 = false;
    mutable bool mThreadSendersDirty : 1 = true;

    MD5Hash mMessageIdMD5; ///< always set
    MD5Hash mInReplyToIdMD5; ///< set only if we're doing threading
    MD5Hash mReferencesIdMD5; ///< set only if we're doing threading
    MD5Hash mStrippedSubjectMD5; ///< set only if we're doing threading
    Akonadi::Item mAkonadiItem;
    ThreadingStatus mThreadingStatus : 4 = ParentMissing;
    bool mSubjectIsPrefixed : 1 = false; ///< set only if we're doing subject based threading
};
} // namespace MessageList
