/******************************************************************************
 *
 *  SPDX-FileCopyrightText: 2008 Szymon Tomasz Stefanek <pragma@kvirc.net>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 *******************************************************************************/

#pragma once

#include "model.h"
#include "parentfinder.h"
#include "threadingcache.h"
#include <QElapsedTimer>
#include <QHash>
#include <QMultiHash>
#include <QTimer>

#include <ctime> // time_t

class QElapsedTimer;
namespace MessageList
{
class ViewItemJob;
class ModelPrivate
{
public:
    explicit ModelPrivate(Model *owner)
        : q(owner)
    {
    }

    void viewItemJobStep();

    enum AttachOptions {
        SkipCacheUpdate = 0,
        StoreInCache = 1
    };
    void attachMessageToParent(MessageItem *pParent, MessageItem *mi, AttachOptions attachOptions = StoreInCache);
    void messageDetachedUpdateParentProperties(MessageItem *oldParent, MessageItem *mi);

    enum ViewItemJobResult {
        ViewItemJobCompleted,
        ViewItemJobInterrupted,
    };
    ViewItemJobResult viewItemJobStepInternal();
    ViewItemJobResult viewItemJobStepInternalForJob(ViewItemJob *job, QElapsedTimer elapsedTimer);

    ViewItemJobResult viewItemJobStepInternalForJobPass1Fill(ViewItemJob *job, QElapsedTimer elapsedTimer);
    ViewItemJobResult viewItemJobStepInternalForJobPass1Cleanup(ViewItemJob *job, QElapsedTimer elapsedTimer);
    ViewItemJobResult viewItemJobStepInternalForJobPass2(ViewItemJob *job, QElapsedTimer elapsedTimer);
    ViewItemJobResult viewItemJobStepInternalForJobPass3(ViewItemJob *job, QElapsedTimer elapsedTimer);
    ViewItemJobResult viewItemJobStepInternalForJobPass4(ViewItemJob *job, QElapsedTimer elapsedTimer);
    void clearJobList();
    void clearUnassignedMessageLists();
    void clearOrphanChildrenHash();
    void clear();

    /*!
     * Re-sorts \a item inside \a parent after the date of its most recent message changed.
     * Returns true if \a parent might be affected by the change.
     */
    bool handleMaxDateChange(MessageItem *parent, MessageItem *item);

    /**
     * This one checks if the parent of item requires an update due to the
     * properties of item (that might have been changed or the item might
     * have been simply added to the parent). The properties
     * are propagated up to the root item. As optimization we ASSUME that
     * the item->parent() exists (is non 0) and is NOT the root item.
     * Be sure to check it before calling this function (it will assert in debug mode anyway).
     * ... ah... and don't be afraid: this is NOT (directly) recursive :)
     */
    void propagateItemPropertiesToParent(MessageItem *item);

    // Slots connected to the underlying StorageModel.

    void slotStorageModelRowsInserted(const QModelIndex &parent, int from, int to);
    void slotStorageModelRowsAboutToBeRemoved(const QModelIndex &parent, int from, int to);
    void slotStorageModelRowsRemoved(const QModelIndex &parent, int from, int to);
    void slotStorageModelDataChanged(const QModelIndex &fromIndex, const QModelIndex &toIndex);
    void slotStorageModelLayoutChanged();

    void setLoading(bool loading);

    /*!
     * Returns whether to wait for more messages before filling the empty model.
     */
    [[nodiscard]] bool waitForFetch() const;

    Model *const q;

    /** counter to avoid infinite recursions in the setStorageModel() function */
    int mRecursionCounterForReset;

    /**
     * The currently set storage model: shallow pointer.
     */
    StorageModel *mStorageModel = nullptr;

    Threading mThreading = Threading::NoThreading;

    /**
     * The timer involved in breaking the "fill" operation in steps
     */
    QTimer mFillStepTimer;

    ParentFinder mParentFinder;

    /**
     * List of unassigned messages, used to handle threading in two passes, pointers are owned!
     */
    QList<MessageItem *> mUnassignedMessageListForPass2;

    /**
     * List of unassigned messages, used to handle threading in two passes, pointers are owned!
     */
    QList<MessageItem *> mUnassignedMessageListForPass3;

    /**
     * List of unassigned messages, used to handle threading in two passes, pointers are owned!
     */
    QList<MessageItem *> mUnassignedMessageListForPass4;

    /**
     * Hash of orphan children used in Pass1Cleanup.
     */
    QHash<MessageItem *, MessageItem *> mOrphanChildrenHash;

    /**
     * Pending fill view jobs, pointers are owned
     */
    QList<ViewItemJob *> mViewItemJobs;

    /**
     * Owned invisible root item, useful to implement algorithms that not need
     * to handle the special case of parentless items. This is never 0.
     */
    MessageItem *mRootItem = nullptr;

    /**
     * The timeout for a single ViewItemJob step
     */
    int mViewItemJobStepChunkTimeout;

    /**
     * The idle time between two ViewItemJob steps
     */
    int mViewItemJobStepIdleInterval;

    /**
     * The number of messages we process at once in a ViewItemJob step without
     * checking the timeouts above.
     */
    int mViewItemJobStepMessageCheckCount;

    QMultiHash<qint64, MessageItem *> mMessagesByItemId;

    /*!
     * The messages of the rows that are about to be removed from the storage.
     */
    QList<MessageItem *> mRemovedMessages;

    /**
     * Set to true in the first large loading job.
     * Reset to false when the job finishes.
     *
     * Please note that this is NOT set for later jobs: only for the first (possibly huge) one.
     */
    bool mLoading;

    /*!
     * Time since the folder was opened.
     */
    QElapsedTimer mOpenTimer;

    /**
     * This pointer is passed to the MessageItem functions that insert children.
     * When we work with disconnected UI this pointer becomes 0.
     */
    Model *mModelForItemFunctions = nullptr;

    /**
     * Vector of signal-slot connections between StorageModel and us
     */
    QList<QMetaObject::Connection> mStorageModelConnections;

    /**
     * Caches child - parent relation based on Akonadi ID and persists the cache
     * in a file for each Collection. This allows for very fast reconstruction of
     * threading.
     */
    ThreadingCache mThreadingCache;
};
} // namespace MessageList
