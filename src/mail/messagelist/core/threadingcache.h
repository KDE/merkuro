/******************************************************************************
 *
 *  SPDX-FileCopyrightText: 2016 Daniel Vrátil <dvratil@kde.org>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 *******************************************************************************/

#pragma once

#include "aggregation.h"
#include <QHash>

namespace MessageList
{
namespace Core
{
class MessageItem;

class ThreadingCache
{
public:
    ThreadingCache();
    ~ThreadingCache();

    [[nodiscard]] bool isEnabled() const;
    void setEnabled(bool enabled);

    void load(const QString &id, Aggregation::Threading threading);
    void save();

    void addItemToCache(MessageItem *mi);

    void updateParent(MessageItem *mi, MessageItem *parent);

    [[nodiscard]] MessageItem *parentForItem(MessageItem *mi, qint64 &parentId) const;

    void expireParent(MessageItem *item);

private:
    QHash<qint64 /* child */, qint64 /* parent */> mParentCache;
    QHash<qint64 /* ID */, MessageItem *> mItemCache;

    QString mCacheId;
    Aggregation::Threading mThreading = Aggregation::NoThreading;
    bool mEnabled = true;
};
} // namespace Core
} // namespace MessageList
