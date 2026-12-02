/*!****************************************************************************
 *
 *  SPDX-FileCopyrightText: 2008 Szymon Tomasz Stefanek <pragma@kvirc.net>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 *******************************************************************************/

#pragma once

#include <QList>

#include <ctime> // for time_t

#include "md5hash.h"

#include <Akonadi/Item>
#include <Akonadi/MessageStatus>

#include <QString>
#include <QStringList>

namespace MessageList
{
class Model;

/**
 * A single item of the MessageList tree managed by MessageList::Model: a message with its
 * threading data, or the invisible root of the tree.
 */
class MessageItem
{
    friend class Model;
    friend class ModelPrivate;

public:
    /*!
     * \enum Type
     * \brief The type of the MessageItem.
     */
    enum Type : uint8_t {
        Message, ///< This item is a message
        InvisibleRoot ///< This item is the root of the tree, there is only one per Model.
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
     * attached to the "rowsInserted()" signal, most notably QTreeView.
     *
     * This will also make all the children viewable.
     * \param model The model.
     * \param bViewable Whether the item should be viewable.
     */
    void setViewable(Model *model, bool bViewable);

    /*!
     * \brief Return the list of child items. May be null.
     * \return List of child items or null.
     */
    [[nodiscard]] QList<MessageItem *> *childItems() const;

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
     * A structure used with MessageList::MessageItem::childItemStats().
     * Contains counts of total and unread messages in a subtree.
     */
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

    /*!
     * Returns the sender of this item, as displayed in the From header.
     */
    [[nodiscard]] const QString &sender() const;
    void setSender(const QString &sender);

    /*!
     * Returns the number of unread messages below this item, not counting the item itself.
     * This is kept up-to-date when children are attached, detached or change their status.
     */
    [[nodiscard]] int unreadDescendantCount() const;

    /*!
     * Returns the distinct senders of this item and of the items below it,
     * in tree order. The list is cached and recomputed only after the subtree changed.
     */
    [[nodiscard]] const QStringList &threadSenders() const;

    /*!
     * Appends an MessageItem to this item's child list.
     * The Model is used for beginInsertRows()/endInsertRows() calls.
     */
    int appendChildItem(Model *model, MessageItem *child);

    /*!
     * Removes a child from this item's child list without deleting it.
     * The Model is used for beginRemoveRows()/endRemoveRows() calls.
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

    /// Whether the subject of the message has a reply or forward prefix. Set only when threading by subject.
    void setSubjectIsPrefixed(bool subjectIsPrefixed);
    [[nodiscard]] bool subjectIsPrefixed() const;

    [[nodiscard]] MD5Hash strippedSubjectMD5() const;
    void setStrippedSubjectMD5(MD5Hash md5);

    [[nodiscard]] ThreadingStatus threadingStatus() const;
    void setThreadingStatus(ThreadingStatus threadingStatus);

    [[nodiscard]] Akonadi::Item akonadiItem() const;
    void setAkonadiItem(const Akonadi::Item &item);

    /// Returns the topmost message of the thread containing this message.
    [[nodiscard]] MessageItem *topmostMessage();

    /*!
     * Inserts \a child in the children list, sorted by the date of the most recent message.
     * Children are sorted by ascending date if \a ascending is true, by descending date otherwise.
     * The Model is used for beginInsertRows()/endInsertRows() calls.
     */
    int insertChildItem(Model *model, MessageItem *child, bool ascending);

    /*!
     * Checks if \a child is in the wrong position in the children list, sorted as by insertChildItem().
     */
    [[nodiscard]] bool childItemNeedsReSorting(MessageItem *child, bool ascending);

private:
    /**
     * Internal handler for managing the children list.
     */
    void childItemDead(MessageItem *child);

    /**
     * Must be called right before \a child is inserted in the children list.
     * Adds the unread messages of the child subtree to this item and its ancestors.
     */
    void childAttached(MessageItem *child);

    /**
     * Must be called right before \a child is removed from the children list.
     */
    void childDetached(MessageItem *child);

    /**
     * Adds \a unreadDelta to the unread count of this item and of all its attached ancestors,
     * and invalidates their cached senders.
     */
    void subtreeChanged(int unreadDelta);

    QList<MessageItem *> *mChildItems = nullptr; ///< List of children, may be 0
    MessageItem *mParent = nullptr; ///< The parent view item
    time_t mMaxDate = 0; ///< The maximum date in the subtree
    time_t mDate = 0; ///< The date of the message
    qint64 mItemId = 0; ///< The Akonadi item id
    QString mSender; ///< The sender of the message
    mutable QStringList mThreadSenders; ///< Cache for MessageItem::threadSenders()
    int mUnreadCount = 0; ///< The number of unread messages in the subtree, including this item
    Akonadi::MessageStatus mStatus; ///< The status of the message
    int mThisItemIndexGuess = 0; ///< The guess for the index in the parent's child list
    const Type mType; ///< The type of this item
    bool mIsViewable : 1 = false; ///< Is this item attached to the viewable root ?
    bool mIsAttached : 1 = false; ///< Is this item in the children list of its parent ?
    bool mIsUnread : 1 = false; ///< Whether this item is an unread message, counted in mUnreadCount
    mutable bool mThreadSendersDirty : 1 = true; ///< Whether mThreadSenders must be recomputed

    MD5Hash mMessageIdMD5; ///< always set
    MD5Hash mInReplyToIdMD5; ///< set only if we're doing threading
    MD5Hash mReferencesIdMD5; ///< set only if we're doing threading
    MD5Hash mStrippedSubjectMD5; ///< set only if we're doing threading
    Akonadi::Item mAkonadiItem;
    ThreadingStatus mThreadingStatus : 4 = ParentMissing;
    bool mSubjectIsPrefixed : 1 = false; ///< set only if we're doing subject based threading
};
} // namespace MessageList
