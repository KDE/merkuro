// SPDX-FileCopyrightText: 2026 Claudio Cambra <claudio.cambra@kde.org>
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "mailpresentationmodel.h"

#include "storagemodel.h"

using namespace MessageList;

MailPresentationModel::MailPresentationModel(QObject *parent)
    : Model(parent)
{
    Model::setThreading(m_threading);
}

MailPresentationModel::~MailPresentationModel()
{
    setStorageModel(nullptr);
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

    if (m_collectionSelectionModel) {
        disconnect(m_collectionSelectionModel, &QItemSelectionModel::selectionChanged, this, &MailPresentationModel::collectionsChanged);
    }
    m_collectionSelectionModel = collectionSelectionModel;
    if (collectionSelectionModel) {
        connect(collectionSelectionModel, &QItemSelectionModel::selectionChanged, this, &MailPresentationModel::collectionsChanged);
        connect(collectionSelectionModel, &QObject::destroyed, this, &MailPresentationModel::rebuildStorageModel);
    }
    rebuildStorageModel();
    Q_EMIT collectionSelectionModelChanged();
}

MailPresentationModel::Threading MailPresentationModel::threading() const
{
    return static_cast<Threading>(m_threading);
}

void MailPresentationModel::setThreading(Threading threading)
{
    if (this->threading() == threading) {
        return;
    }

    m_threading = static_cast<MessageList::Threading>(threading);
    // The model doesn't reload by itself when the threading changes.
    Model::setThreading(m_threading);
    if (m_storageModel) {
        setStorageModel(m_storageModel.get());
    }
    Q_EMIT threadingChanged();
}

void MailPresentationModel::rebuildStorageModel()
{
    setStorageModel(nullptr);
    m_storageModel.reset();

    if (m_entityTreeModel && m_collectionSelectionModel) {
        m_storageModel = std::make_unique<StorageModel>(m_entityTreeModel, m_collectionSelectionModel);
        setStorageModel(m_storageModel.get());
    }
}

QHash<int, QByteArray> MailPresentationModel::roleNames() const
{
    auto roles = Model::roleNames();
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

    // The threading model answers the Akonadi roles and the thread summary roles.
    switch (role) {
    case ThreadSectionDateRole:
    case UnreadDescendantCountRole:
    case IsThreadRootRole:
    case ThreadSendersRole:
        return Model::data(index, role);
    default:
        break;
    }
    if (role < Akonadi::EntityTreeModel::UserRole) {
        return Model::data(index, role);
    }

    const auto item = Model::data(index, Akonadi::EntityTreeModel::ItemRole).value<Akonadi::Item>();
    return AbstractMailModel::dataFromItem(item, role);
}
