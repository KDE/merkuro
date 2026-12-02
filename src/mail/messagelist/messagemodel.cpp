/******************************************************************************
 *
 *  SPDX-FileCopyrightText: 2026 Claudio Cambra <claudio.cambra@kde.org>
 *
 *  SPDX-License-Identifier: LGPL-2.1-or-later
 *
 *******************************************************************************/

#include "messagemodel.h"

#include "core/aggregation.h"
#include "core/item.h"
#include "core/model.h"
#include "storagemodel.h"

#include <Akonadi/EntityTreeModel>
#include <QItemSelectionModel>
#include <QPointer>

namespace MessageList
{
class MessageModel::Private
{
public:
    explicit Private(MessageModel *q)
        : q(q)
        , coreModel(std::make_unique<Core::Model>(q))
    {
        aggregation.setThreading(threading);
        coreModel->setAggregation(&aggregation);
    }

    ~Private()
    {
        coreModel->setStorageModel(nullptr);
        storageModel.reset();
        coreModel.reset();
    }

    void rebuildStorageModel()
    {
        coreModel->setStorageModel(nullptr);
        storageModel.reset();

        if (entityTreeModel && collectionSelectionModel) {
            storageModel = std::make_unique<MessageList::StorageModel>(entityTreeModel, collectionSelectionModel, q);
            coreModel->setStorageModel(storageModel.get());
        }
    }

    MessageModel *const q;
    Core::Aggregation aggregation;
    std::unique_ptr<Core::Model> coreModel;
    std::unique_ptr<MessageList::StorageModel> storageModel;
    QPointer<QAbstractItemModel> entityTreeModel;
    QPointer<QItemSelectionModel> collectionSelectionModel;
    Core::Aggregation::Threading threading = Core::Aggregation::PerfectReferencesAndSubject;
};

MessageModel::MessageModel(QObject *parent)
    : QIdentityProxyModel(parent)
    , d(new Private(this))
{
    setSourceModel(d->coreModel.get());
}

MessageModel::~MessageModel()
{
    setSourceModel(nullptr);
}

void MessageModel::setEntityTreeModel(QAbstractItemModel *model)
{
    if (d->entityTreeModel == model) {
        return;
    }

    d->entityTreeModel = model;
    if (model) {
        connect(model, &QObject::destroyed, this, [this] {
            if (!d->entityTreeModel) {
                d->rebuildStorageModel();
            }
        });
    }
    d->rebuildStorageModel();
}

void MessageModel::setCollectionSelectionModel(QItemSelectionModel *selectionModel)
{
    if (d->collectionSelectionModel == selectionModel) {
        return;
    }

    d->collectionSelectionModel = selectionModel;
    if (selectionModel) {
        connect(selectionModel, &QObject::destroyed, this, [this] {
            if (!d->collectionSelectionModel) {
                d->rebuildStorageModel();
            }
        });
    }
    d->rebuildStorageModel();
}

void MessageModel::setThreading(Core::Aggregation::Threading threading)
{
    if (d->threading == threading) {
        return;
    }

    d->threading = threading;
    d->aggregation.setThreading(threading);
    d->coreModel->setAggregation(&d->aggregation);
    if (d->storageModel) {
        d->coreModel->setStorageModel(d->storageModel.get());
    }
}

Core::Aggregation::Threading MessageModel::threading() const
{
    return d->threading;
}

QModelIndex MessageModel::indexForItemId(Akonadi::Item::Id id) const
{
    if (id <= 0) {
        return {};
    }

    QList<QModelIndex> pending;
    for (int row = 0; row < rowCount(); ++row) {
        pending.append(index(row, 0));
    }

    while (!pending.isEmpty()) {
        const auto candidate = pending.takeFirst();
        if (candidate.data(Akonadi::EntityTreeModel::ItemIdRole).toLongLong() == id) {
            return candidate;
        }

        for (int row = 0; row < rowCount(candidate); ++row) {
            pending.append(index(row, 0, candidate));
        }
    }

    return {};
}

QModelIndex MessageModel::threadRoot(const QModelIndex &index) const
{
    if (!index.isValid()) {
        return {};
    }

    auto root = index;
    while (true) {
        const auto parentIndex = parent(root);
        if (!parentIndex.isValid()) {
            break;
        }
        root = parentIndex;
    }
    return root;
}

namespace
{
const Core::Item *itemForIndex(const MessageModel *model, const QModelIndex &index)
{
    if (!index.isValid()) {
        return nullptr;
    }
    return static_cast<const Core::Item *>(model->mapToSource(index).internalPointer());
}
}

QDateTime MessageModel::threadDate(const QModelIndex &index) const
{
    const auto item = itemForIndex(this, threadRoot(index));
    if (!item || item->maxDate() <= 0) {
        return {};
    }
    return QDateTime::fromSecsSinceEpoch(item->maxDate());
}

int MessageModel::unreadDescendantCount(const QModelIndex &index) const
{
    const auto item = itemForIndex(this, index);
    return item ? item->unreadDescendantCount() : 0;
}

QStringList MessageModel::threadSenders(const QModelIndex &index) const
{
    const auto item = itemForIndex(this, index);
    return item ? item->threadSenders() : QStringList();
}
}
