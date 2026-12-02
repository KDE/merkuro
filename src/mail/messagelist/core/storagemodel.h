/*
    SPDX-FileCopyrightText: 2008 Szymon Tomasz Stefanek <pragma@kvirc.net>
    SPDX-FileCopyrightText: 2009 Kevin Ottens <ervin@kde.org>

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <Akonadi/Item>

#include <QString>

#include <memory>

class QAbstractItemModel;
class QItemSelectionModel;

namespace Akonadi
{
class EntityMimeTypeFilterModel;
class MessageStatus;
class SelectionProxyModel;
}

namespace KMime
{
class Message;
}

namespace MessageList
{
namespace Core
{
class MessageItem;

/**
 * Provides the messages of the collections selected in an Akonadi::EntityTreeModel
 * as a flat list and fills the MessageItem objects of the Model from them.
 */
class StorageModel
{
public:
    /**
     * Specifies which threading data has to be filled in by fillMessageItemThreadingData().
     */
    enum ThreadingDataSubset {
        PerfectThreadingOnly, ///< Only the data for messageIdMD5 and inReplyToMD5 is needed
        PerfectThreadingPlusReferences, ///< messageIdMD5, inReplyToMD5, referencesIdMD5
        PerfectThreadingReferencesAndSubject ///< All of the above plus subject stuff
    };

    explicit StorageModel(QAbstractItemModel *model, QItemSelectionModel *selectionModel);
    ~StorageModel();

    /**
     * Returns the flat model of the messages. The Model listens to its row signals.
     */
    [[nodiscard]] QAbstractItemModel *itemModel() const;

    /**
     * Returns an unique id of the selected collections, used for the threading cache.
     */
    [[nodiscard]] QString id() const;

    [[nodiscard]] int rowCount() const;

    /**
     * Fills the basic data of \a mi from the message at \a row.
     * Returns false if the row doesn't contain a message.
     */
    [[nodiscard]] bool initializeMessageItem(MessageItem *mi, int row) const;

    /**
     * Fills the threading data of \a mi from the message at \a row.
     */
    void fillMessageItemThreadingData(MessageItem *mi, int row, ThreadingDataSubset subset) const;

    /**
     * Updates the data of \a mi that might have changed in the message at \a row.
     */
    void updateMessageItemData(MessageItem *mi, int row) const;

    /**
     * Stores \a status as the status of the message at \a row.
     */
    void setMessageItemStatus(MessageItem *mi, int row, Akonadi::MessageStatus status);

private:
    [[nodiscard]] Akonadi::Item itemForRow(int row) const;
    [[nodiscard]] std::shared_ptr<KMime::Message> messageForRow(int row) const;

    QItemSelectionModel *const mSelectionModel;
    std::unique_ptr<Akonadi::SelectionProxyModel> mChildrenFilterModel;
    std::unique_ptr<Akonadi::EntityMimeTypeFilterModel> mItemFilterModel;
};
} // namespace Core
} // namespace MessageList
