// SPDX-FileCopyrightText: 2016-2026 Laurent Montel <montel@kde.org>
// SPDX-FileCopyrightText: 2009 Thomas McGuire <mcguire@kde.org>
// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL

#include "subjectutil.h"

#include <KMime/Message>
#include <QRegularExpression>

using namespace Qt::Literals::StringLiterals;

namespace
{
const QStringList replyPrefixes{u"Re\\s*:"_s, u"Re\\[\\d+\\]:"_s, u"Re\\d+:"_s};
const QStringList forwardPrefixes{u"Fwd:"_s, u"FW:"_s};

QString cleanSubject(const KMime::Message &message, const QStringList &prefixRegExps, const QString &newPrefix)
{
    const auto subject = message.subject();
    if (!subject) {
        return {};
    }
    return SubjectUtil::replacePrefixes(subject->asUnicodeString(), prefixRegExps, newPrefix);
}
}

QString SubjectUtil::replacePrefixes(const QString &subject, const QStringList &prefixRegExps, const QString &newPrefix)
{
    // Anchored to the beginning of the subject and matching one or more of the prefixes
    const QRegularExpression regex(u"^(?:\\s+|(?:%1))+\\s*"_s.arg(prefixRegExps.join(u")|(?:"_s)), QRegularExpression::CaseInsensitiveOption);
    const auto match = regex.match(subject);
    if (match.hasMatch()) {
        return QString(subject).replace(0, match.capturedLength(0), newPrefix + u' ');
    }
    return newPrefix + u' ' + subject;
}

QString SubjectUtil::stripOffPrefixes(const QString &subject)
{
    static const QRegularExpression regex(u"^(?:\\s+|(?:%1))+\\s*"_s.arg((replyPrefixes + forwardPrefixes).join(u")|(?:"_s)),
                                          QRegularExpression::CaseInsensitiveOption);
    const auto match = regex.match(subject);
    if (match.hasMatch()) {
        return subject.mid(match.capturedEnd(0));
    }
    return subject;
}

QString SubjectUtil::replySubject(const KMime::Message &message)
{
    return cleanSubject(message, replyPrefixes, u"Re:"_s);
}

QString SubjectUtil::forwardSubject(const KMime::Message &message)
{
    return cleanSubject(message, forwardPrefixes, u"Fwd:"_s);
}
