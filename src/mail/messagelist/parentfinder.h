/******************************************************************************
 *
 *  SPDX-FileCopyrightText: 2008 Szymon Tomasz Stefanek <pragma@kvirc.net>
 *  SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 *******************************************************************************/

#pragma once

#include "md5hash.h"

#include <QHash>
#include <QList>
#include <QMultiHash>

namespace MessageList
{
class MessageItem;

/*!
 * Finds the thread parent of a message among the loaded messages.
 *
 * The messages are indexed by their Message-Id, by the last entry of their References
 * header and by their subject without the reply and forward prefixes. It also keeps track
 * of the replies whose parent isn't loaded yet, so that they can be moved below it once
 * it appears.
 */
class ParentFinder
{
public:
    /*!
     * Indexes \a mi so that it can be found as the parent of other messages.
     * The threading data of \a mi must be filled in.
     */
    void addMessage(MessageItem *mi);

    /*!
     * Removes \a mi from the index, and from the replies waiting for their parent.
     */
    void removeMessage(MessageItem *mi);

    /*!
     * Returns the message with the Message-Id \a id, or nullptr if it isn't loaded.
     */
    [[nodiscard]] MessageItem *messageWithId(MD5Hash id) const;

    /*!
     * Looks for the parent of \a mi by its In-Reply-To header, then by its References header.
     * Sets the threading status of \a mi: perfect for a parent found by In-Reply-To, imperfect
     * for one found by References, and missing or not threadable otherwise. Circular references
     * are rejected.
     */
    MessageItem *findParent(MessageItem *mi) const;

    /*!
     * Looks for the closest older message with the same subject, at least two minutes and at most
     * six weeks older, and sets the threading status of \a mi. Only for prefixed subjects without
     * a parent found by findParent().
     */
    MessageItem *guessParent(MessageItem *mi) const;

    /*!
     * Remembers that \a mi waits for the message from its In-Reply-To header to appear,
     * because it has no parent or an imperfect one. Does nothing for messages without
     * In-Reply-To header.
     */
    void addWaitingForParent(MessageItem *mi);
    void removeWaitingForParent(MessageItem *mi);
    [[nodiscard]] bool isWaitingForParent(MessageItem *mi) const;

    /*!
     * Returns the messages whose In-Reply-To header points to \a parent.
     */
    [[nodiscard]] QList<MessageItem *> messagesWaitingFor(const MessageItem *parent) const;

    void clear();

private:
    // A folder can hold several copies of a message
    QMultiHash<MD5Hash, MessageItem *> mMessagesById;
    QMultiHash<MD5Hash, MessageItem *> mMessagesByInReplyToId;
    // Sorted by date
    QHash<MD5Hash, QList<MessageItem *>> mMessagesByReferencesId;
    QHash<MD5Hash, QList<MessageItem *>> mMessagesBySubject;
};
} // namespace MessageList
