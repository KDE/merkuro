/*
    SPDX-FileCopyrightText: 2009 Kevin Ottens <ervin@kde.org>

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "core/storagemodelbase.h"

#include <Akonadi/Collection>
#include <Akonadi/Item>
#include <QList>

#include <memory>

class QAbstractItemModel;
class QItemSelectionModel;

namespace KMime
{
class Message;
}

namespace MessageList
{
namespace Core
{
class MessageItem;
}

/*!
 * \class MessageList::StorageModel
 * \inmodule MessageList
 * \inheaderfile MessageList/StorageModel
 *
 * The Akonadi specific implementation of the Core::StorageModel.
 */
class StorageModel : public MessageList::Core::StorageModel
{
    Q_OBJECT

public:
    /*!
     * \brief Create a StorageModel wrapping the specified folder.
     * \param model The item model.
     * \param selectionModel The selection model.
     * \param parent The parent object.
     */
    explicit StorageModel(QAbstractItemModel *model, QItemSelectionModel *selectionModel, QObject *parent = nullptr);
    /*!
     * \brief Destructor.
     */
    ~StorageModel() override;

    /*!
     * \brief Get ID.
     * \return The ID string.
     */
    [[nodiscard]] QString id() const override;
    [[nodiscard]] bool initializeMessageItem(MessageList::Core::MessageItem *mi, int row) const override;

    /*!
     * \brief Get initial unread row count guess.
     * \return The initial unread row count guess.
     */
    /*!
     */
    void fillMessageItemThreadingData(MessageList::Core::MessageItem *mi, int row, ThreadingDataSubset subset) const override;
    /*!
     */
    void updateMessageItemData(MessageList::Core::MessageItem *mi, int row) const override;
    /*!
     */
    void setMessageItemStatus(MessageList::Core::MessageItem *mi, int row, Akonadi::MessageStatus status) override;

    /*!
     */
    [[nodiscard]] QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    [[nodiscard]] int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    /*!
     */
    [[nodiscard]] QModelIndex index(int row, int column, const QModelIndex &parent = QModelIndex()) const override;
    /*!
     */
    [[nodiscard]] QModelIndex parent(const QModelIndex &index) const override;
    /*!
     */
    [[nodiscard]] int rowCount(const QModelIndex &parent = QModelIndex()) const override;

    /*!
     */

    /*!
     */
    [[nodiscard]] Akonadi::Item itemForRow(int row) const;
    /*!
     */
    [[nodiscard]] std::shared_ptr<KMime::Message> messageForRow(int row) const;

private:
    class StorageModelPrivate;
    std::unique_ptr<StorageModelPrivate> const d;
};
} // namespace MessageList
