// SPDX-FileCopyrightText: 2026 Claudio Cambra <claudio.cambra@kde.org>
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "mailpresentationmodel.h"

#include "messagelist/core/item.h"
#include "messagelist/core/model.h"
#include "messagelist/core/storagemodel.h"

#include <QDateTime>

using namespace MessageList;

MailPresentationModel::MailPresentationModel(QObject *parent)
    : QIdentityProxyModel(parent)
    , m_threadingModel(std::make_unique<Core::Model>(this))
{
    m_aggregation.setThreading(Core::Aggregation::PerfectReferencesAndSubject);
    m_threadingModel->setAggregation(&m_aggregation);
    setSourceModel(m_threadingModel.get());

    // The thread summary roles of an item depend on the items below it.
    connect(m_threadingModel.get(), &QAbstractItemModel::dataChanged, this, [this](const QModelIndex &topLeft, const QModelIndex &bottomRight) {
        for (int row = topLeft.row(); row <= bottomRight.row(); ++row) {
            notifyThreadSummaryChanged(m_threadingModel->index(row, 0, topLeft.parent()));
        }
    });
    connect(m_threadingModel.get(), &QAbstractItemModel::rowsInserted, this, [this](const QModelIndex &parent) {
        notifyThreadSummaryChanged(parent);
    });
    connect(m_threadingModel.get(), &QAbstractItemModel::rowsRemoved, this, [this](const QModelIndex &parent) {
        notifyThreadSummaryChanged(parent);
    });
}

MailPresentationModel::~MailPresentationModel()
{
    setSourceModel(nullptr);
    m_threadingModel->setStorageModel(nullptr);
}

QAbstractItemModel *MailPresentationModel::entryTreeModel() const
{
    return m_entityTreeModel;
}

void MailPresentationModel::setEntityTreeModel(QAbstractItemModel *entityTreeModel)
{
    if (m_entityTreeModel == entityTreeModel) {
        return;
    }

    m_entityTreeModel = entityTreeModel;
    if (entityTreeModel) {
        connect(entityTreeModel, &QObject::destroyed, this, &MailPresentationModel::rebuildStorageModel);
    }
    rebuildStorageModel();
    Q_EMIT entityTreeModelChanged();
}

QItemSelectionModel *MailPresentationModel::collectionSelectionModel() const
{
    return m_collectionSelectionModel;
}

void MailPresentationModel::setCollectionSelectionModel(QItemSelectionModel *collectionSelectionModel)
{
    if (m_collectionSelectionModel == collectionSelectionModel) {
        return;
    }

    m_collectionSelectionModel = collectionSelectionModel;
    if (collectionSelectionModel) {
        connect(collectionSelectionModel, &QObject::destroyed, this, &MailPresentationModel::rebuildStorageModel);
    }
    rebuildStorageModel();
    Q_EMIT collectionSelectionModelChanged();
}

MailPresentationModel::Threading MailPresentationModel::threading() const
{
    return static_cast<Threading>(m_aggregation.threading());
}

void MailPresentationModel::setThreading(Threading threading)
{
    if (this->threading() == threading) {
        return;
    }

    m_aggregation.setThreading(static_cast<Core::Aggregation::Threading>(threading));
    // The model doesn't reload by itself when the aggregation changes.
    m_threadingModel->setAggregation(&m_aggregation);
    if (m_storageModel) {
        m_threadingModel->setStorageModel(m_storageModel.get());
    }
    Q_EMIT threadingChanged();
}

void MailPresentationModel::rebuildStorageModel()
{
    m_threadingModel->setStorageModel(nullptr);
    m_storageModel.reset();

    if (m_entityTreeModel && m_collectionSelectionModel) {
        m_storageModel = std::make_unique<Core::StorageModel>(m_entityTreeModel, m_collectionSelectionModel);
        m_threadingModel->setStorageModel(m_storageModel.get());
    }
}

void MailPresentationModel::notifyThreadSummaryChanged(const QModelIndex &sourceIndex)
{
    for (auto index = sourceIndex; index.isValid(); index = index.parent()) {
        const auto proxyIndex = mapFromSource(index);
        Q_EMIT dataChanged(proxyIndex, proxyIndex, {ThreadSectionDateRole, UnreadDescendantCountRole, ThreadSendersRole});
    }
}

const Core::Item *MailPresentationModel::itemForSourceIndex(const QModelIndex &sourceIndex) const
{
    return static_cast<const Core::Item *>(sourceIndex.internalPointer());
}

QHash<int, QByteArray> MailPresentationModel::roleNames() const
{
    auto roles = QIdentityProxyModel::roleNames();
    const auto mailRoles = AbstractMailModel::roleNames();
    for (auto it = mailRoles.cbegin(), end = mailRoles.cend(); it != end; ++it) {
        roles.insert(it.key(), it.value());
    }
    return roles;
}

QVariant MailPresentationModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid()) {
        return {};
    }

    if (role < Akonadi::EntityTreeModel::UserRole) {
        return QIdentityProxyModel::data(index, role);
    }

    const auto sourceIndex = mapToSource(index);
    if (role == ThreadSectionDateRole) {
        auto rootIndex = sourceIndex;
        while (rootIndex.parent().isValid()) {
            rootIndex = rootIndex.parent();
        }
        const auto maxDate = itemForSourceIndex(rootIndex)->maxDate();
        return maxDate > 0 ? QVariant(formatDate(QDateTime::fromSecsSinceEpoch(maxDate))) : QVariant();
    }
    if (role == UnreadDescendantCountRole) {
        return itemForSourceIndex(sourceIndex)->unreadDescendantCount();
    }
    if (role == IsThreadRootRole) {
        return !sourceIndex.parent().isValid();
    }
    if (role == ThreadSendersRole) {
        return itemForSourceIndex(sourceIndex)->threadSenders();
    }

    const auto item = QIdentityProxyModel::data(index, Akonadi::EntityTreeModel::ItemRole).value<Akonadi::Item>();
    return AbstractMailModel::dataFromItem(item, role);
}
