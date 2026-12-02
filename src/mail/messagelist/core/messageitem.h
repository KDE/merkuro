/******************************************************************************
 *
 *  SPDX-FileCopyrightText: 2008 Szymon Tomasz Stefanek <pragma@kvirc.net>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 *******************************************************************************/

#pragma once

#include "core/item.h"
#include "core/md5hash.h"
#include "core/modelinvariantindex.h"

namespace Akonadi
{
class Item;
}

namespace MessageList
{
namespace Core
{
class MessageItemPrivate;

/**
 * The MessageItem class describes the message tree node: it holds the threading data
 * and the Akonadi item of a single message.
 */
class MessageItem : public Item, public ModelInvariantIndex
{
public:
    enum ThreadingStatus {
        PerfectParentFound, ///< this message found a perfect parent to attach to
        ImperfectParentFound, ///< this message found an imperfect parent to attach to (might be fixed later)
        ParentMissing, ///< this message might belong to a thread but its parent is actually missing
        NonThreadable ///< this message does not look as being threadable
    };

    explicit MessageItem();
    ~MessageItem() override;

    [[nodiscard]] MD5Hash messageIdMD5() const;
    void setMessageIdMD5(MD5Hash md5);

    [[nodiscard]] MD5Hash inReplyToIdMD5() const;
    void setInReplyToIdMD5(MD5Hash md5);

    [[nodiscard]] MD5Hash referencesIdMD5() const;
    void setReferencesIdMD5(MD5Hash md5);

    /// Whether the subject of the message has a reply or forward prefix. Set only when threading by subject.
    void setSubjectIsPrefixed(bool subjectIsPrefixed);
    [[nodiscard]] bool subjectIsPrefixed() const;

    [[nodiscard]] MD5Hash strippedSubjectMD5() const;
    void setStrippedSubjectMD5(MD5Hash md5);

    [[nodiscard]] ThreadingStatus threadingStatus() const;
    void setThreadingStatus(ThreadingStatus threadingStatus);

    [[nodiscard]] Akonadi::Item akonadiItem() const;
    void setAkonadiItem(const Akonadi::Item &item);

    /// Returns the topmost parent item that is not a group header or the root.
    [[nodiscard]] MessageItem *topmostMessage();

private:
    Q_DECLARE_PRIVATE(MessageItem)
};
} // namespace Core
} // namespace MessageList
