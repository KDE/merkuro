// SPDX-FileCopyrightText: 2026 Claudio Cambra <claudio.cambra@kde.org>
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "abstractmailmodel.h"

#include "messagelist/core/aggregation.h"
#include <QIdentityProxyModel>
#include <QItemSelectionModel>
#include <QPointer>
#include <qqmlregistration.h>

#include <memory>

namespace MessageList::Core
{
class Item;
class Model;
class StorageModel;
}

/// Threaded list of the messages in the collections selected in an Akonadi::EntityTreeModel.
class MailPresentationModel : public QIdentityProxyModel, public AbstractMailModel
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QAbstractItemModel *entryTreeModel READ entryTreeModel WRITE setEntityTreeModel NOTIFY entityTreeModelChanged)
    Q_PROPERTY(
        QItemSelectionModel *collectionSelectionModel READ collectionSelectionModel WRITE setCollectionSelectionModel NOTIFY collectionSelectionModelChanged)
    Q_PROPERTY(Threading threading READ threading WRITE setThreading NOTIFY threadingChanged)

public:
    enum Threading {
        NoThreading = MessageList::Core::Aggregation::NoThreading,
        PerfectReferencesAndSubject = MessageList::Core::Aggregation::PerfectReferencesAndSubject,
    };
    Q_ENUM(Threading)

    explicit MailPresentationModel(QObject *parent = nullptr);
    ~MailPresentationModel() override;

    [[nodiscard]] QAbstractItemModel *entryTreeModel() const;
    void setEntityTreeModel(QAbstractItemModel *entityTreeModel);

    [[nodiscard]] QItemSelectionModel *collectionSelectionModel() const;
    void setCollectionSelectionModel(QItemSelectionModel *collectionSelectionModel);

    [[nodiscard]] Threading threading() const;
    void setThreading(Threading threading);

    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;
    QVariant data(const QModelIndex &index, int role) const override;

Q_SIGNALS:
    void entityTreeModelChanged();
    void collectionSelectionModelChanged();
    void threadingChanged();

private:
    void rebuildStorageModel();
    void notifyThreadSummaryChanged(const QModelIndex &sourceIndex);
    [[nodiscard]] const MessageList::Core::Item *itemForSourceIndex(const QModelIndex &sourceIndex) const;

    MessageList::Core::Aggregation m_aggregation;
    std::unique_ptr<MessageList::Core::Model> m_threadingModel;
    std::unique_ptr<MessageList::Core::StorageModel> m_storageModel;
    QPointer<QAbstractItemModel> m_entityTreeModel;
    QPointer<QItemSelectionModel> m_collectionSelectionModel;
};
