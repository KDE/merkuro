// SPDX-FileCopyrightText: 2016-2026 Laurent Montel <montel@kde.org>
// SPDX-FileCopyrightText: 2009 Thomas McGuire <mcguire@kde.org>
// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL

#pragma once

#include <QString>
#include <QStringList>

namespace KMime
{
class Message;
}

namespace SubjectUtil
{
/// Replaces recognized prefixes at the start of \p subject with \p newPrefix, or prepends it if none is found.
[[nodiscard]] QString replacePrefixes(const QString &subject, const QStringList &prefixRegExps, const QString &newPrefix);

/// Removes all recognized reply and forward prefixes from the start of \p subject.
[[nodiscard]] QString stripOffPrefixes(const QString &subject);

[[nodiscard]] QString replySubject(const KMime::Message &message);
[[nodiscard]] QString forwardSubject(const KMime::Message &message);
}
