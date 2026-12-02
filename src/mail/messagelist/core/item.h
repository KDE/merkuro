/*!****************************************************************************
 *
 *  SPDX-FileCopyrightText: 2008 Szymon Tomasz Stefanek <pragma@kvirc.net>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 *******************************************************************************/

#pragma once

#include <QList>
#include <QString>

#include <ctime> // for time_t

#include <Akonadi/MessageStatus>

#include <QString>
#include <QStringList>

namespace MessageList
{
namespace Core
{
class ItemPrivate;
class Model;

/*!
 * \class MessageList::Core::Item
 * \inmodule MessageList
 * \inheaderfile MessageList/Item
 *
 * A single item of the MessageList tree managed by MessageList::Model.
 *
 * This class stores basic information needed in all the subclasses which
 * at the moment of writing is MessageItem.
 */
class Item
{
    friend class Model;
    friend class ModelPrivate;

public:
    /*!
     * \enum Type
     * \brief The type of the Item.
     */
    enum Type : uint8_t {
        Message, ///< This item is a MessageItem
        InvisibleRoot ///< This item is just Item and it's the only InvisibleRoot per Model.
    };

protected:
    /*!
     * \brief Creates an Item. Only derived classes and MessageList::Model should access this.
     * \param type The type of the item.
     */
    Item(Type type);
    /*!
     * \brief Creates an Item with private data.
     * \param type The type of the item.
     * \param dd Pointer to private data.
     */
    Item(Type type, ItemPrivate *dd);

public:
    /*!
     * \brief Destroys the Item. Should be protected just like the constructor but the QList<>
     * helpers need to access it, so it's public actually.
     */
    virtual ~Item();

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
     * \brief Return true if Item pointed by it is an ancestor of this item (that is,
     * if it is its parent, parent of its parent, parent of its parent of its parent etc...
     * \param it The item to check.
     * \return True if it is an ancestor.
     */
    [[nodiscard]] bool hasAncestor(const Item *it) const;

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
    [[nodiscard]] QList<Item *> *childItems() const;

    /*!
     * \brief Returns the child item at position idx or 0 if idx is out of the allowable range.
     * \param idx The index of the child item.
     * \return The child item at the given index or nullptr.
     */
    [[nodiscard]] Item *childItem(int idx) const;

    /*!
     * Returns the first child item, if any.
     */
    [[nodiscard]] Item *firstChildItem() const;

    /*!
     * Returns the number of children of this Item.
     */
    [[nodiscard]] int childItemCount() const;

    /*!
     * A structure used with MessageList::Item::childItemStats().
     * Contains counts of total and unread messages in a subtree.
     */
    class ChildItemStats
    {
    public:
        unsigned int mTotalChildCount; // total
        unsigned int mUnreadChildCount; // unread only
    public:
        ChildItemStats()
            : mTotalChildCount(0)
            , mUnreadChildCount(0)
        {
        }
    };

    /*!
     * Returns the actual index of the child Item item or -1 if
     * item is not a child of this Item.
     */
    int indexOfChildItem(Item *item) const;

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
     * Returns the parent Item in the tree, or 0 if this item isn't attached to the tree.
     * Please note that even if this item has a non-zero parent, it can be still non viewable.
     * That is: the topmost parent of this item may be not attached to the viewable root.
     */
    [[nodiscard]] Item *parent() const;

    /*!
     * Sets the parent for this item. You should also take care of inserting
     * this item in the parent's child list.
     */
    void setParent(Item *pParent);

    /*!
     * Returns the status associated to this Item.
     */
    const Akonadi::MessageStatus &status() const;

    /*!
     * Sets the status associated to this Item.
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
     * Appends an Item to this item's child list.
     * The Model is used for beginInsertRows()/endInsertRows() calls.
     */
    int appendChildItem(Model *model, Item *child);

    /*!
     * Removes a child from this item's child list without deleting it.
     * The Model is used for beginRemoveRows()/endRemoveRows() calls.
     */
    void takeChildItem(Model *model, Item *child);

    /*!
     * Kills all the child items without emitting any signal, recursively.
     * It should be used only when MessageList::Model is reset() afterwards.
     */
    void killAllChildItems();

protected:
    ItemPrivate *const d_ptr;
    Q_DECLARE_PRIVATE(Item)
};
} // namespace Core
} // namespace MessageList
