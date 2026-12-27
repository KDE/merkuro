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
class SelectionProxyModel;
}

namespace KMime
{
class Message;
}

namespace MessageList
{
class MessageItem;

/*!
 * Provides the messages of the collections selected in an Akonadi::EntityTreeModel as a flat list,
 * and fills the MessageItem objects of the Model from them.
 */
class StorageModel
{
public:
    explicit StorageModel(QAbstractItemModel *model, QItemSelectionModel *selectionModel);
    ~StorageModel();

    /*!
     * Returns the flat model of the messages. The Model listens to its signals to update the tree.
     */
    [[nodiscard]] QAbstractItemModel *itemModel() const;

    /*!
     * Returns a unique id of the selected collections, used as the name of the threading cache file.
     */
    [[nodiscard]] QString id() const;

    /*!
     * Returns whether Akonadi is still fetching the messages of the selected collections.
     */
    [[nodiscard]] bool isFetching() const;

    [[nodiscard]] int rowCount() const;
    [[nodiscard]] Akonadi::Item::Id itemIdForRow(int row) const;

    /*!
     * Fills the date, the sender, the status and the Akonadi item of \a mi from the message at \a row.
     * Returns false if the row doesn't contain a message.
     */
    [[nodiscard]] bool initializeMessageItem(MessageItem *mi, int row) const;

    /*!
     * Fills the hashes of the Message-Id, In-Reply-To, References and subject of \a mi,
     * used to find its thread parent. Must be called after initializeMessageItem().
     */
    void fillMessageItemThreadingData(MessageItem *mi) const;

    /*!
     * Updates the status and the Akonadi item of \a mi after the message at \a row changed.
     */
    void updateMessageItemData(MessageItem *mi, int row) const;

private:
    void setItemData(MessageItem *mi, const Akonadi::Item &item) const;
    [[nodiscard]] Akonadi::Item itemForRow(int row) const;

    QItemSelectionModel *const mSelectionModel;
    std::unique_ptr<Akonadi::SelectionProxyModel> mChildrenFilterModel;
    std::unique_ptr<Akonadi::EntityMimeTypeFilterModel> mItemFilterModel;
};
} // namespace MessageList
