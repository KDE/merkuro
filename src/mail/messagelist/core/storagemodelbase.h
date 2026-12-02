/******************************************************************************
 *
 *  SPDX-FileCopyrightText: 2008 Szymon Tomasz Stefanek <pragma@kvirc.net>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 *******************************************************************************/

#pragma once

#include <QAbstractItemModel>
#include <QList>
namespace Akonadi
{
class MessageStatus;
}

namespace MessageList
{
namespace Core
{
class MessageItem;

/*!
 * \class MessageList::Core::StorageModel
 * \inmodule MessageList
 * \inheaderfile MessageList/StorageModelBase
 * The QAbstractItemModel based interface that you need
 * to provide for your storage to work with MessageList.
 */
class StorageModel : public QAbstractItemModel
{
    Q_OBJECT

public:
    /*!
     */
    explicit StorageModel(QObject *parent = nullptr);
    /*!
     */
    ~StorageModel() override;

    /*!
     * Returns an unique id for this Storage collection.
     * FIXME: This could be embedded in "name()" ?
     */
    virtual QString id() const = 0;

    virtual bool initializeMessageItem(MessageItem *it, int row) const = 0;

    /*!
     */
    enum ThreadingDataSubset {
        PerfectThreadingOnly, ///< Only the data for messageIdMD5 and inReplyToMD5 is needed
        PerfectThreadingPlusReferences, ///< messageIdMD5, inReplyToMD5, referencesIdMD5
        PerfectThreadingReferencesAndSubject ///< All of the above plus subject stuff
    };

    /*!
     * This method should use the inner model implementation to fill in the specified subset of
     * threading data for the specified MessageItem from the underlying storage slot at
     * the specified row index.
     */
    virtual void fillMessageItemThreadingData(MessageItem *mi, int row, ThreadingDataSubset subset) const = 0;

    /*!
     * This method should use the inner model implementation to re-fill the date, the status,
     * the encryption state, the signature state and eventually update the min/max dates
     * for the specified MessageItem from the underlying storage slot at the specified row index.
     */
    virtual void updateMessageItemData(MessageItem *mi, int row) const = 0;

    /*!
     * This method should use the inner model implementation to associate the new status
     * to the specified message item. The new status should be stored (but doesn't need
     * to be set as mi->status() itself as the caller is responsible for this).
     */
    virtual void setMessageItemStatus(MessageItem *mi, int row, Akonadi::MessageStatus status) = 0;

    /*!
     * The implementation-specific mime data for this list of items.
     *    Called when the user initiates a drag from the messagelist.
     */
};
} // namespace Core
} // namespace MessageList
