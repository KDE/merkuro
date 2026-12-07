// SPDX-FileCopyrightText: 2026 Carl Schwan <carlschwan@kde.org>
// SPDX-License-Identifier: LGPL-2.0-or-later

#include "composerstate.h"
#include "subjectutil.h"

#include <KLocalizedString>
#include <QRegularExpression>
#include <QStringTokenizer>

using namespace Qt::Literals::StringLiterals;

namespace
{
bool mentionsAttachment(const QString &subject, const QString &body)
{
    const auto keywords = i18nc("Comma-separated words or phrases indicating an email attachment", "attachment,attachments,attached").split(u',');
    QStringList patterns;
    for (const auto &keyword : keywords) {
        const auto trimmed = keyword.trimmed();
        if (!trimmed.isEmpty()) {
            patterns.append(QRegularExpression::escape(trimmed));
        }
    }
    if (patterns.isEmpty()) {
        return false;
    }

    const QRegularExpression pattern(u"\\b(?:%1)\\b"_s.arg(patterns.join(u'|')),
                                     QRegularExpression::CaseInsensitiveOption | QRegularExpression::UseUnicodePropertiesOption);
    if (SubjectUtil::stripOffPrefixes(subject) == subject && pattern.match(subject).hasMatch()) {
        return true;
    }

    for (const auto &line : QStringView(body).tokenize(u'\n')) {
        if (!line.trimmed().startsWith(u'>') && pattern.matchView(line).hasMatch()) {
            return true;
        }
    }
    return false;
}
}

ComposerState::ComposerState(QObject *parent)
    : QObject(parent)
    , m_headerModel(new MailHeaderModel(this))
    , m_attachmentModel(new AttachmentModel(this))
{
}

uint ComposerState::identityUoid() const
{
    return m_identityUoid;
}

void ComposerState::setIdentityUoid(uint identityUoid)
{
    if (m_identityUoid == identityUoid) {
        return;
    }
    m_identityUoid = identityUoid;
    Q_EMIT identityUoidChanged();
}

QString ComposerState::subject() const
{
    return m_subject;
}

void ComposerState::setSubject(const QString &subject)
{
    if (m_subject == subject) {
        return;
    }
    m_subject = subject;
    Q_EMIT subjectChanged();
}

QString ComposerState::body() const
{
    return m_body;
}

void ComposerState::setBody(const QString &body)
{
    if (m_body == body) {
        return;
    }
    m_body = body;
    Q_EMIT bodyChanged();
}

MailHeaderModel *ComposerState::headerModel() const
{
    return m_headerModel;
}

AttachmentModel *ComposerState::attachmentModel() const
{
    return m_attachmentModel;
}

QStringList ComposerState::sendWarnings(const QString &subject, const QString &body, const QString &signature) const
{
    QStringList warnings;
    const auto trimmedSubject = subject.trimmed();
    if (trimmedSubject.isEmpty()) {
        warnings.append(i18nc("@info", "This message has no subject."));
    }

    auto content = body;
    if (!signature.isEmpty() && content.endsWith(signature)) {
        content.chop(signature.size());
    }

    if (content.trimmed().isEmpty()) {
        warnings.append(i18nc("@info", "This message has no body text."));
    }

    if (m_attachmentModel->rowCount() == 0 && mentionsAttachment(trimmedSubject, content)) {
        warnings.append(i18nc("@info", "This message mentions an attachment, but no files are attached."));
    }
    return warnings;
}

ComposerState::Snapshot ComposerState::snapshot() const
{
    Snapshot result;
    result.identityUoid = m_identityUoid;
    result.subject = m_subject;
    result.body = m_body;
    result.attachments = m_attachmentModel->attachments();
    result.cryptography = m_cryptography;
    for (int row = 0; row < m_headerModel->rowCount(); ++row) {
        const auto index = m_headerModel->index(row, 0);
        const auto address = index.data(MailHeaderModel::ValueRole).toString().trimmed();
        if (address.isEmpty()) {
            continue;
        }
        switch (index.data(MailHeaderModel::TypeRole).value<MailHeaderModel::Header>()) {
        case MailHeaderModel::To:
            result.to.append(address);
            break;
        case MailHeaderModel::CC:
            result.cc.append(address);
            break;
        case MailHeaderModel::BCC:
            result.bcc.append(address);
            break;
        case MailHeaderModel::ReplyTo:
            result.replyTo.append(address);
            break;
        case MailHeaderModel::From:
            break;
        }
    }
    return result;
}

bool ComposerState::sign() const
{
    return m_cryptography.sign;
}

void ComposerState::setSign(bool sign)
{
    auto options = m_cryptography;
    options.sign = sign;
    setCryptography(options);
}

bool ComposerState::encrypt() const
{
    return m_cryptography.encrypt;
}

void ComposerState::setEncrypt(bool encrypt)
{
    auto options = m_cryptography;
    options.encrypt = encrypt;
    setCryptography(options);
}

ComposerState::CryptoProtocol ComposerState::cryptoProtocol() const
{
    return m_cryptography.protocol;
}

void ComposerState::setCryptoProtocol(CryptoProtocol protocol)
{
    auto options = m_cryptography;
    options.protocol = protocol;
    setCryptography(options);
}

ComposerState::Cryptography ComposerState::cryptography() const
{
    return m_cryptography;
}

void ComposerState::setCryptography(const Cryptography &cryptography)
{
    if (m_cryptography == cryptography) {
        return;
    }
    m_cryptography = cryptography;
    Q_EMIT cryptographyChanged();
}

#include "moc_composerstate.cpp"
