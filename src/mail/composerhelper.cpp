// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

#include "composerhelper.h"

#include <KLocalizedString>
#include <MessageCore/StringUtil>
#include <MimeTreeParserCore/ObjectTreeParser>
#include <QRegularExpression>
#include <QSet>
#include <QTextDocument>

#include <algorithm>
#include <utility>

using namespace Qt::Literals::StringLiterals;

namespace
{
template<typename Header>
QList<KMime::Types::Mailbox> mailboxes(const Header *header)
{
    return header ? header->mailboxes() : QList<KMime::Types::Mailbox>{};
}

template<typename Header>
QString headerText(const Header *header)
{
    return header ? header->asUnicodeString() : QString{};
}

bool decryptionFailed(const QSharedPointer<MimeTreeParser::Core::MessagePart> &part)
{
    if (const auto encrypted = part.dynamicCast<MimeTreeParser::Core::EncryptedMessagePart>(); encrypted && !encrypted->isDecryptable()) {
        return true;
    }
    const auto children = part->subParts();
    for (const auto &child : children) {
        if (decryptionFailed(child)) {
            return true;
        }
    }
    return false;
}

QString bodyText(KMime::Message &message, QString &error)
{
    MimeTreeParser::Core::ObjectTreeParser parser;
    parser.parseObjectTree(message.encodedContent());
    parser.decryptAndVerify();
    if (parser.parsedPart() && decryptionFailed(parser.parsedPart())) {
        error = i18n("The original message could not be decrypted.");
        return {};
    }
    const auto plainText = parser.plainTextContent();
    if (!plainText.isEmpty()) {
        return plainText;
    }
    QTextDocument document;
    document.setHtml(parser.htmlContent());
    return document.toPlainText();
}
}

ComposerHelper::Message ComposerHelper::reply(KMime::Message &message, const QStringList &ownAddresses, bool replyAll)
{
    Message result;
    result.subject = MessageCore::StringUtil::replySubject(&message);
    const auto text = bodyText(message, result.error);
    if (!result.error.isEmpty()) {
        return result;
    }

    const auto &original = std::as_const(message);
    const auto isMe = [&ownAddresses](const KMime::Types::Mailbox &mailbox) {
        return ownAddresses.contains(QString::fromUtf8(mailbox.address()), Qt::CaseInsensitive);
    };
    auto authors = mailboxes(original.replyTo());
    if (const auto header = original.headerByType("Mail-Reply-To")) {
        authors = KMime::Types::Mailbox::listFrom7BitString(header->as7BitString());
    }
    if (authors.isEmpty()) {
        authors = mailboxes(original.from());
    }

    auto to = authors;
    const auto senders = mailboxes(original.from());
    if (!senders.isEmpty() && std::all_of(senders.cbegin(), senders.cend(), isMe)) {
        to = mailboxes(original.to());
    }
    if (const auto followup = original.headerByType("Mail-Followup-To")) {
        to = KMime::Types::Mailbox::listFrom7BitString(followup->as7BitString());
    } else if (!replyAll) {
        if (const auto listPost = original.headerByType("List-Post"); listPost && !original.replyTo()) {
            static const QRegularExpression mailto(u"<\\s*mailto:([^?>]+)(?:\\?[^>]*)?>"_s, QRegularExpression::CaseInsensitiveOption);
            const auto match = mailto.match(listPost->asUnicodeString());
            if (match.hasMatch()) {
                KMime::Types::Mailbox list;
                list.fromUnicodeString(match.captured(1));
                to = {list};
            }
        }
    }

    QSet<QByteArray> seen;
    const auto append = [&seen, &isMe](const QList<KMime::Types::Mailbox> &addresses, QList<KMime::Types::Mailbox> &target) {
        for (const auto &address : addresses) {
            const auto key = address.address().toLower();
            if (!key.isEmpty() && !isMe(address) && !seen.contains(key)) {
                seen.insert(key);
                target.append(address);
            }
        }
    };
    QList<KMime::Types::Mailbox> recipients;
    append(to, recipients);
    QList<KMime::Types::Mailbox> cc;
    if (replyAll && !original.headerByType("Mail-Followup-To")) {
        append(authors, recipients);
        append(mailboxes(original.to()), cc);
        append(mailboxes(original.cc()), cc);
    }
    // Keep replies to oneself possible when there are no other recipients.
    if (recipients.isEmpty() && cc.isEmpty() && !to.isEmpty()) {
        recipients.append(to.constFirst());
    }
    result.to = KMime::Types::Mailbox::listToUnicodeString(recipients);
    result.cc = KMime::Types::Mailbox::listToUnicodeString(cc);

    auto lines = text.split(u'\n');
    for (auto &line : lines) {
        line.prepend(u"> "_s);
    }
    result.body = i18nc("%1 is the original sender", "%1 wrote:\n", headerText(original.from())) + lines.join(u'\n') + u'\n';
    return result;
}

ComposerHelper::Message ComposerHelper::forward(KMime::Message &message)
{
    Message result;
    result.subject = MessageCore::StringUtil::forwardSubject(&message);
    const auto text = bodyText(message, result.error);
    const auto &original = std::as_const(message);
    result.body = i18n("---------- Forwarded message ----------\n") + i18n("From: %1\n", headerText(original.from()))
        + i18n("Date: %1\n", headerText(original.date())) + i18n("Subject: %1\n", headerText(original.subject())) + i18n("To: %1\n", headerText(original.to()));
    if (const auto cc = original.cc(); cc && !cc->isEmpty()) {
        result.body += i18n("CC: %1\n", cc->asUnicodeString());
    }
    result.body += u'\n' + text;
    return result;
}
