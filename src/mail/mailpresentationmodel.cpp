// SPDX-FileCopyrightText: 2026 Claudio Cambra <claudio.cambra@kde.org>
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "mailpresentationmodel.h"

MailPresentationModel::MailPresentationModel(QObject *parent)
    : QIdentityProxyModel(parent)
    , m_messageModel(std::make_unique<MessageList::MessageModel>(this))
{
    setSourceModel(m_messageModel.get());

    // The thread summary roles of an item depend on the items below it.
    connect(m_messageModel.get(), &QAbstractItemModel::dataChanged, this, [this](const QModelIndex &topLeft, const QModelIndex &bottomRight) {
        for (int row = topLeft.row(); row <= bottomRight.row(); ++row) {
            notifyThreadSummaryChanged(m_messageModel->index(row, 0, topLeft.parent()));
        }
    });
    connect(m_messageModel.get(), &QAbstractItemModel::rowsInserted, this, [this](const QModelIndex &parent) {
        notifyThreadSummaryChanged(parent);
    });
    connect(m_messageModel.get(), &QAbstractItemModel::rowsRemoved, this, [this](const QModelIndex &parent) {
        notifyThreadSummaryChanged(parent);
    });
}

Akonadi::EntityTreeModel *MailPresentationModel::entryTreeModel() const
{
    return m_entityTreeModel;
}

void MailPresentationModel::setEntityTreeModel(Akonadi::EntityTreeModel *entityTreeModel)
{
    if (m_entityTreeModel == entityTreeModel) {
        return;
    }

    m_entityTreeModel = entityTreeModel;
    m_messageModel->setEntityTreeModel(entityTreeModel);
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
    m_messageModel->setCollectionSelectionModel(collectionSelectionModel);
    Q_EMIT collectionSelectionModelChanged();
}

MailPresentationModel::Threading MailPresentationModel::threading() const
{
    return static_cast<Threading>(m_messageModel->threading());
}

void MailPresentationModel::notifyThreadSummaryChanged(const QModelIndex &sourceIndex)
{
    for (auto index = sourceIndex; index.isValid(); index = index.parent()) {
        const auto proxyIndex = mapFromSource(index);
        Q_EMIT dataChanged(proxyIndex, proxyIndex, {ThreadSectionDateRole, UnreadDescendantCountRole, ThreadSendersRole});
    }
}

void MailPresentationModel::setThreading(Threading threading)
{
    if (this->threading() == threading) {
        return;
    }

    m_messageModel->setThreading(static_cast<MessageList::Core::Aggregation::Threading>(threading));
    Q_EMIT threadingChanged();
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
        const auto threadDate = m_messageModel->threadDate(sourceIndex);
        return threadDate.isValid() ? QVariant(formatDate(threadDate)) : QVariant();
    }
    if (role == UnreadDescendantCountRole) {
        return m_messageModel->unreadDescendantCount(sourceIndex);
    }
    if (role == IsThreadRootRole) {
        return !sourceIndex.parent().isValid();
    }
    if (role == ThreadSendersRole) {
        return m_messageModel->threadSenders(sourceIndex);
    }

    const auto item = QIdentityProxyModel::data(index, Akonadi::EntityTreeModel::ItemRole).value<Akonadi::Item>();
    return AbstractMailModel::dataFromItem(item, role);
}
