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

#include <memory>

namespace MessageList
{
namespace Core
{

class Item;
class MessageItem;
class StorageModel;
class ModelPrivate;
class Aggregation;

/**
 * This class manages the huge tree of displayable MessageItems.
 * The tree is exposed via a 'hacked' QAbstractItemModel interface to a QTreeView
 * subclass (which is MessageList::View).
 *
 * The keypoint in this class is that it has to be non-blocking in manipulating the tree:
 * fill, cleanup and update operations are performed in timed chunks. Perfect non-blocking
 * behaviour is not possible since there are some small operations that basically can't be
 * split in chunks. However, these exceptions apply to a minority of tasks and in the
 * average case the user will not notice.
 *
 * The data for building the tree is obtained from a subclass of StorageModel. The
 * StorageModel must offer a consistent rappresentation of a "flat" folder containing
 * messages.
 */
class Model : public QAbstractItemModel
{
    friend class Item;
    friend class ItemPrivate;

    Q_OBJECT
public:
    explicit Model(QObject *parent = nullptr);

    /**
     * Destroys the mighty model along with the tree of items it manages.
     */
    ~Model() override;

    /**
     * Sets the storage model from that the messages to be displayed should be fetched.
     * The model is then reset and a new fill operation is started. The fill operation may
     * or may not complete before setStorageModel() returns. This depends on the
     * size of the folder.
     */
    void setStorageModel(StorageModel *storageModel);

    /**
     * Sets the Aggregation mode.
     * Does not reload the model in any way: you need to call setStorageModel( storageModel() ) for this to happen.
     * The pointer ownership remains of the caller which must ensure its validity until the next
     * call to setAggretation() or until this Model dies. The caller, in fact, is Widget which
     * takes care of meeting the above conditions. The aggregation pointer must not be null.
     */
    void setAggregation(const Aggregation *aggregation);

    // Mandatory QAbstractItemModel interface.

    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QModelIndex index(int row, int column, const QModelIndex &parent = QModelIndex()) const override;
    QModelIndex index(Item *item, int column) const;
    QModelIndex parent(const QModelIndex &index) const override;
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;

private:
    friend class ModelPrivate;
    std::unique_ptr<ModelPrivate> const d;
};
} // namespace Core
} // namespace MessageList
