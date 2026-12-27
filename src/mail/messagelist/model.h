/******************************************************************************
 *
 *  SPDX-FileCopyrightText: 2008 Szymon Tomasz Stefanek <pragma@kvirc.net>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 *******************************************************************************/

#pragma once

#include "threading.h"

#include <QAbstractItemModel>
#include <QList>

#include <memory>

namespace MessageList
{

class MessageItem;
class StorageModel;
class ModelPrivate;

/**
 * This class manages the huge tree of displayable MessageItems, threaded by their
 * In-Reply-To and References headers and their subjects.
 *
 * The keypoint in this class is that it has to be non-blocking in manipulating the tree:
 * fill and cleanup operations are performed in timed chunks. Perfect non-blocking
 * behaviour is not possible since there are some small operations that basically can't be
 * split in chunks. However, these exceptions apply to a minority of tasks and in the
 * average case the user will not notice.
 *
 * The data for building the tree is obtained from a StorageModel. The
 * StorageModel must offer a consistent rappresentation of a "flat" folder containing
 * messages.
 */
class Model : public QAbstractItemModel
{
    friend class MessageItem;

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

    /*!
     * Doesn't reload the model: call setStorageModel() again for this.
     */
    void setThreading(Threading threading);

    /*!
     * Returns whether the messages of the folder are being fetched or threaded for the first time.
     */
    [[nodiscard]] bool isLoading() const;

    // Mandatory QAbstractItemModel interface.

    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QModelIndex index(int row, int column, const QModelIndex &parent = QModelIndex()) const override;
    QModelIndex index(MessageItem *item, int column) const;
    QModelIndex parent(const QModelIndex &index) const override;
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;

Q_SIGNALS:
    void loadingChanged();

protected:
    /*!
     * Must be called when other collections are selected, to wait until their messages are fetched.
     */
    void collectionsChanged();

private:
    /*!
     * Notifies that the thread summary roles of \a item and its ancestors changed.
     */
    void threadSummaryChanged(MessageItem *item);

    friend class ModelPrivate;
    std::unique_ptr<ModelPrivate> const d;
};
} // namespace MessageList
