/******************************************************************************
 *
 *  SPDX-FileCopyrightText: 2008 Szymon Tomasz Stefanek <pragma@kvirc.net>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 *******************************************************************************/

#pragma once

#include "item_p.h"
#include "messageitem.h"

#include <Akonadi/Item>

namespace MessageList
{
namespace Core
{
class MessageItemPrivate : public ItemPrivate
{
public:
    explicit MessageItemPrivate(MessageItem *qq);
    ~MessageItemPrivate() override;

    MD5Hash mMessageIdMD5; ///< always set
    MD5Hash mInReplyToIdMD5; ///< set only if we're doing threading
    MD5Hash mReferencesIdMD5; ///< set only if we're doing threading
    MD5Hash mStrippedSubjectMD5; ///< set only if we're doing threading
    Akonadi::Item mAkonadiItem;
    MessageItem::ThreadingStatus mThreadingStatus : 4;
    bool mSubjectIsPrefixed : 1; ///< set only if we're doing subject based threading
};
}
}
