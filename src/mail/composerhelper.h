// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

#pragma once

#include <KMime/Message>
#include <QStringList>

namespace ComposerHelper
{
struct Message {
    QString to;
    QString cc;
    QString subject;
    QString body;
    QString error;
};

[[nodiscard]] QString bodyText(KMime::Message &message, QString &error);
[[nodiscard]] Message reply(KMime::Message &message, const QStringList &ownAddresses, bool replyAll);
[[nodiscard]] Message forward(KMime::Message &message);
}
