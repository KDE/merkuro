/******************************************************************************
 *
 *  SPDX-FileCopyrightText: 2016 Daniel Vrátil <dvratil@kde.org>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 *******************************************************************************/

#pragma once

#include <QHash>

namespace MessageList
{
class MessageItem;

class ThreadingCache
{
public:
    ThreadingCache();
    ~ThreadingCache();

    [[nodiscard]] bool isEnabled() const;
    void setEnabled(bool enabled);

    void load(const QString &id);
    void save();

    void addItemToCache(MessageItem *mi);
    /*!
     * Forgets the items, which are about to be deleted, but keeps the known parents.
     */
    void clearItems();

    void updateParent(MessageItem *mi, MessageItem *parent);

    [[nodiscard]] MessageItem *parentForItem(MessageItem *mi, qint64 &parentId) const;

    void expireParent(MessageItem *item);

private:
    QHash<qint64 /* child */, qint64 /* parent */> mParentCache;
    QHash<qint64 /* ID */, MessageItem *> mItemCache;

    QString mCacheId;
    bool mEnabled = true;
};
} // namespace MessageList
