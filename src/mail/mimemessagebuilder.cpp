// SPDX-FileCopyrightText: 2026 Carl Schwan <carlschwan@kde.org>
// SPDX-License-Identifier: LGPL-2.0-or-later

#include "mimemessagebuilder.h"

#include <KLocalizedString>
#include <KMime/Headers>
#include <KMime/Util>
#include <Libkleo/Enum>
#include <Libkleo/Formatting>
#include <Libkleo/KeyCache>
#include <Libkleo/KeyResolverCore>
#include <QGpgME/EncryptJob>
#include <QGpgME/Protocol>
#include <QGpgME/SignJob>

#include <gpgme++/encryptionresult.h>
#include <gpgme++/keylistresult.h>
#include <gpgme++/signingresult.h>

#include <QDateTime>
#include <QSet>
#include <QTimer>

#include <algorithm>

using namespace Qt::Literals::StringLiterals;

namespace
{
QString normalizedAddress(const QString &address)
{
    return QString::fromStdString(GpgME::UserID::addrSpecFromString(address.toUtf8().constData()));
}

QStringList envelopeAddresses(const QStringList &addresses, QSet<QString> &seen)
{
    QStringList result;
    for (const auto &address : addresses) {
        const auto mailboxes = KMime::Types::Mailbox::listFromUnicodeString(address);
        for (const auto &mailbox : mailboxes) {
            const auto email = QString::fromUtf8(mailbox.address());
            const auto normalized = normalizedAddress(email);
            if (!seen.contains(normalized)) {
                seen.insert(normalized);
                result.append(email);
            }
        }
    }
    return result;
}

void setPlainText(KMime::Content &content, const QString &body)
{
    content.contentType()->setMimeType("text/plain");
    content.contentType()->setCharset("utf-8");
    content.contentTransferEncoding()->setEncoding(KMime::Headers::CEquPr);
    content.setBody(KMime::CRLFtoLF(body.toUtf8()));
}
std::unique_ptr<KMime::Content> makeBody(const ComposerState::Snapshot &snapshot)
{
    auto content = std::make_unique<KMime::Content>();
    if (snapshot.attachments.isEmpty()) {
        setPlainText(*content, snapshot.body);
    } else {
        content->contentType()->setMimeType("multipart/mixed");
        content->contentType()->setBoundary(KMime::multiPartBoundary());
        content->contentTransferEncoding()->setEncoding(KMime::Headers::CE7Bit);

        auto text = std::make_unique<KMime::Content>();
        setPlainText(*text, snapshot.body);
        content->appendContent(std::move(text));

        for (const auto &attachment : snapshot.attachments) {
            auto part = std::make_unique<KMime::Content>();
            // An attached multipart document is a file, not this part's MIME structure.
            const auto mimeType = attachment.mimeType.isEmpty() || attachment.mimeType.startsWith("multipart/") ? QByteArrayLiteral("application/octet-stream")
                                                                                                                : attachment.mimeType;
            part->contentType()->setMimeType(mimeType);
            part->contentDisposition()->setDisposition(KMime::Headers::CDattachment);
            part->contentDisposition()->setFilename(attachment.fileName);
            if (mimeType == "message/rfc822") {
                // RFC 2046 forbids base64 for encapsulated messages.
                const auto encoding =
                    KMime::encodingsForData(attachment.data).contains(KMime::Headers::CE7Bit) ? KMime::Headers::CE7Bit : KMime::Headers::CE8Bit;
                part->contentTransferEncoding()->setEncoding(encoding);
                part->setBody(KMime::CRLFtoLF(attachment.data));
            } else {
                part->contentTransferEncoding()->setEncoding(KMime::Headers::CEbase64);
                part->setBody(attachment.data);
            }
            content->appendContent(std::move(part));
        }
    }

    content->assemble();
    return content;
}

std::unique_ptr<KMime::Content> multipart(const QByteArray &type, const QString &protocol)
{
    auto content = std::make_unique<KMime::Content>();
    content->contentType()->setMimeType(type);
    content->contentType()->setBoundary(KMime::multiPartBoundary());
    content->contentType()->setParameter("protocol", protocol);
    content->contentTransferEncoding()->setEncoding(KMime::Headers::CE7Bit);
    return content;
}
}

MimeMessageBuilder::MimeMessageBuilder(ComposerState::Snapshot snapshot, QString from, QObject *parent)
    : KJob(parent)
    , m_snapshot(std::move(snapshot))
    , m_from(std::move(from))
{
    setCapabilities(KJob::Killable);
}

MimeMessageBuilder::~MimeMessageBuilder()
{
    doKill();
}

void MimeMessageBuilder::setDraft(bool draft)
{
    Q_ASSERT(!m_started);
    m_draft = draft;
}

void MimeMessageBuilder::start()
{
    if (m_started || isFinished()) {
        return;
    }
    m_started = true;
    // Keep completion asynchronous even when no cryptography is requested.
    QTimer::singleShot(0, this, &MimeMessageBuilder::prepare);
}

QList<MimeMessageBuilder::PreparedMessage> MimeMessageBuilder::messages() const
{
    return isFinished() && !error() ? m_messages : QList<PreparedMessage>();
}

bool MimeMessageBuilder::doKill()
{
    disconnect(m_keyListingConnection);
    if (m_cryptoJob) {
        disconnect(m_cryptoJob, nullptr, this, nullptr);
        m_cryptoJob->slotCancel();
        m_cryptoJob = nullptr;
    }
    return true;
}

void MimeMessageBuilder::fail(Error error, const QString &message)
{
    m_messages.clear();
    setError(error);
    setErrorText(message);
    emitResult();
}

void MimeMessageBuilder::prepare()
{
    if (!reportActivity(i18n("Preparing message…"))) {
        return;
    }
    if (!m_draft && !prepareVariants()) {
        return;
    }
    m_date = QDateTime::currentDateTime();
    m_content = makeBody(m_snapshot);
    const auto &crypto = m_snapshot.cryptography;
    if (m_draft) {
        m_variants.append(Variant{});
        finishMessage();
        return;
    }
    if (!crypto.sign && !crypto.encrypt) {
        finishMessage();
        return;
    }
    if (crypto.protocol != ComposerState::OpenPGP && crypto.protocol != ComposerState::SMime) {
        fail(UnsupportedConfiguration, i18n("The selected cryptography protocol is not supported."));
        return;
    }

    m_keyCache = Kleo::KeyCache::mutableInstance();
    if (m_keyCache->initialized()) {
        resolveKeys();
        return;
    }
    m_keyListingConnection = connect(m_keyCache.get(), &Kleo::KeyCache::keyListingDone, this, [this](const GpgME::KeyListResult &result) {
        disconnect(m_keyListingConnection);
        if (result.error()) {
            fail(KeyResolutionError, Kleo::Formatting::errorAsString(result.error()));
        } else {
            resolveKeys();
        }
    });
    m_keyCache->startKeyListing();
}

bool MimeMessageBuilder::prepareVariants()
{
    QSet<QString> seen;
    PreparedMessage visible;
    visible.to = envelopeAddresses(m_snapshot.to, seen);
    visible.cc = envelopeAddresses(m_snapshot.cc, seen);
    const auto bcc = envelopeAddresses(m_snapshot.bcc, seen);
    if (!m_snapshot.cryptography.encrypt) {
        visible.bcc = bcc;
        m_variants.append({visible, {}});
    } else {
        if (!visible.to.isEmpty() || !visible.cc.isEmpty()) {
            m_variants.append({visible, {}});
        }
        for (const auto &address : bcc) {
            PreparedMessage hidden;
            hidden.bcc = {address};
            m_variants.append({hidden, {}});
        }
        if (m_variants.isEmpty()) {
            fail(KeyResolutionError, i18n("There are no recipients to e-mail."));
            return false;
        }
    }
    return true;
}

void MimeMessageBuilder::resolveKeys()
{
    if (!reportActivity(i18n("Finding signing and encryption keys…"))) {
        return;
    }
    const auto &crypto = m_snapshot.cryptography;
    const auto protocol = crypto.protocol == ComposerState::OpenPGP ? GpgME::OpenPGP : GpgME::CMS;
    Kleo::KeyResolverCore resolver(crypto.encrypt, crypto.sign, protocol);
    resolver.setAllowMixedProtocols(false);
    resolver.setSender(m_from); // Includes encryption to self.
    QStringList recipients;
    for (const auto &variant : std::as_const(m_variants)) {
        recipients += variant.message.to + variant.message.cc + variant.message.bcc;
    }
    resolver.setRecipients(recipients);
    if (!crypto.signingKey.isEmpty()) {
        resolver.setSigningKeys({crypto.signingKey});
    }
    resolver.setOverrideKeys({{protocol, crypto.encryptionKeys}});
    const auto resolved = resolver.resolve();
    if (!(resolved.flags & Kleo::KeyResolverCore::AllResolved) || (resolved.flags & Kleo::KeyResolverCore::Error)) {
        fail(KeyResolutionError, i18n("Suitable signing or encryption keys could not be found for all addresses."));
        return;
    }
    m_signingKeys = resolved.solution.signingKeys;
    if (crypto.sign && m_signingKeys.empty()) {
        fail(KeyResolutionError, i18n("No suitable signing or encryption keys are available."));
        return;
    }
    if (crypto.encrypt) {
        for (auto &variant : m_variants) {
            const auto addresses = QStringList{resolver.normalizedSender()} + variant.message.to + variant.message.cc + variant.message.bcc;
            QSet<QByteArray> seenKeys;
            for (const auto &address : addresses) {
                const auto keys = resolved.solution.encryptionKeys.value(normalizedAddress(address));
                if (keys.empty()) {
                    fail(KeyResolutionError, i18n("No suitable encryption key is available for %1.", address));
                    return;
                }
                for (const auto &key : keys) {
                    const QByteArray fingerprint(key.primaryFingerprint());
                    if (!seenKeys.contains(fingerprint)) {
                        seenKeys.insert(fingerprint);
                        variant.encryptionKeys.push_back(key);
                    }
                }
            }
        }
    }
    if (crypto.sign) {
        signContent();
    } else {
        encryptContent();
    }
}

void MimeMessageBuilder::signContent()
{
    if (!reportActivity(i18n("Signing message…"))) {
        return;
    }
    const bool openPgp = m_snapshot.cryptography.protocol == ComposerState::OpenPGP;
    const auto protocol = openPgp ? QGpgME::openpgp() : QGpgME::smime();
    if (!protocol) {
        fail(CryptographyError, i18n("The cryptography backend is not available."));
        return;
    }
    auto job = protocol->signJob(openPgp, false);
    if (!job) {
        fail(CryptographyError, i18n("The signing backend is not available."));
        return;
    }
    m_cryptoJob = job;
    connect(job, &QGpgME::SignJob::result, this, [this, openPgp](const GpgME::SigningResult &result, const QByteArray &signature) {
        m_cryptoJob = nullptr;
        if (result.error()) {
            fail(CryptographyError, Kleo::Formatting::errorAsString(result.error()));
            return;
        }
        const auto createdSignatures = result.createdSignatures();
        if (createdSignatures.size() != 1 || signature.isEmpty()) {
            fail(CryptographyError, i18n("The cryptography backend did not produce a signature."));
            return;
        }

        auto signedContent = multipart("multipart/signed", openPgp ? u"application/pgp-signature"_s : u"application/pkcs7-signature"_s);
        const auto hash = QString::fromLatin1(createdSignatures.front().hashAlgorithmAsString()).toLower();
        signedContent->contentType()->setParameter("micalg", openPgp ? u"pgp-"_s + hash : hash);

        // Freeze before parsing so reassembly preserves exactly the signed entity.
        auto original = std::make_unique<KMime::Content>();
        original->setContent(m_content->encodedContent());
        original->setFrozen(true);
        original->parse();
        signedContent->appendContent(std::move(original));

        auto signaturePart = std::make_unique<KMime::Content>();
        signaturePart->contentType()->setMimeType(openPgp ? "application/pgp-signature" : "application/pkcs7-signature");
        signaturePart->contentDisposition()->setDisposition(KMime::Headers::CDattachment);
        signaturePart->contentDisposition()->setFilename(openPgp ? u"signature.asc"_s : u"smime.p7s"_s);
        signaturePart->contentTransferEncoding()->setEncoding(openPgp ? KMime::Headers::CE7Bit : KMime::Headers::CEbase64);
        signaturePart->setBody(openPgp ? KMime::CRLFtoLF(signature) : signature);
        signedContent->appendContent(std::move(signaturePart));
        m_content = std::move(signedContent);
        m_content->assemble();
        if (m_snapshot.cryptography.encrypt) {
            encryptContent();
        } else {
            finishMessage();
        }
    });
    const auto error = job->start(m_signingKeys, m_content->encodedContent(KMime::NewlineType::CRLF), GpgME::Detached);
    if (error) {
        job->deleteLater();
        m_cryptoJob = nullptr;
        fail(CryptographyError, Kleo::Formatting::errorAsString(error));
    }
}

void MimeMessageBuilder::encryptContent()
{
    if (!reportActivity(i18n("Encrypting message…"))) {
        return;
    }
    if (m_encryptionInput.isEmpty()) {
        m_encryptionInput = m_content->encodedContent(KMime::NewlineType::CRLF);
    }
    const bool openPgp = m_snapshot.cryptography.protocol == ComposerState::OpenPGP;
    const auto protocol = openPgp ? QGpgME::openpgp() : QGpgME::smime();
    if (!protocol) {
        fail(CryptographyError, i18n("The cryptography backend is not available."));
        return;
    }
    auto job = protocol->encryptJob(openPgp, false);
    if (!job) {
        fail(CryptographyError, i18n("The encryption backend is not available."));
        return;
    }
    m_cryptoJob = job;
    connect(job, &QGpgME::EncryptJob::result, this, [this, openPgp](const GpgME::EncryptionResult &result, const QByteArray &cipherText) {
        m_cryptoJob = nullptr;
        if (result.error()) {
            fail(CryptographyError, Kleo::Formatting::errorAsString(result.error()));
            return;
        }
        if (cipherText.isEmpty()) {
            fail(CryptographyError, i18n("The cryptography backend did not produce an encrypted message."));
            return;
        }
        if (openPgp) {
            auto encrypted = multipart("multipart/encrypted", u"application/pgp-encrypted"_s);
            auto version = std::make_unique<KMime::Content>();
            version->contentType()->setMimeType("application/pgp-encrypted");
            version->contentTransferEncoding()->setEncoding(KMime::Headers::CE7Bit);
            version->setBody("Version: 1\n");
            encrypted->appendContent(std::move(version));
            auto payload = std::make_unique<KMime::Content>();
            payload->contentType()->setMimeType("application/octet-stream");
            payload->contentTransferEncoding()->setEncoding(KMime::Headers::CE7Bit);
            payload->setBody(KMime::CRLFtoLF(cipherText));
            encrypted->appendContent(std::move(payload));
            m_content = std::move(encrypted);
        } else {
            m_content = std::make_unique<KMime::Content>();
            m_content->contentType()->setMimeType("application/pkcs7-mime");
            m_content->contentType()->setParameter("smime-type", u"enveloped-data"_s);
            m_content->contentDisposition()->setDisposition(KMime::Headers::CDattachment);
            m_content->contentDisposition()->setFilename(u"smime.p7m"_s);
            m_content->contentTransferEncoding()->setEncoding(KMime::Headers::CEbase64);
            m_content->setBody(cipherText);
        }
        m_content->assemble();
        finishMessage();
    });
    const auto error = job->start(m_variants.at(m_currentVariant).encryptionKeys, m_encryptionInput, false);
    if (error) {
        job->deleteLater();
        m_cryptoJob = nullptr;
        fail(CryptographyError, Kleo::Formatting::errorAsString(error));
    }
}

void MimeMessageBuilder::finishMessage()
{
    auto message = std::make_shared<KMime::Message>();
    message->setContent(m_content->encodedContent());
    // Keep MIME children immutable, particularly the signed entity, while adding outer headers.
    message->setFrozen(true);
    message->parse();
    message->setFrozen(false);
    message->from()->fromUnicodeString(m_from);
    const auto setHeader = [&message](const char *name, const QString &value) {
        auto header = std::make_unique<KMime::Headers::Generic>(name);
        header->fromUnicodeString(value);
        message->setHeader(std::move(header));
    };
    const auto setRecipients = [this, &setHeader](auto *header, const QStringList &recipients, const char *unexpandedHeader) {
        QStringList addresses;
        QStringList unexpanded;
        for (auto recipient : recipients) {
            if (m_draft) {
                recipient.replace(u'\r', u' ');
                recipient.replace(u'\n', u' ');
                const auto mailboxes = KMime::Types::Mailbox::listFromUnicodeString(recipient);
                if (mailboxes.isEmpty() || std::ranges::any_of(mailboxes, [](const auto &mailbox) {
                        return mailbox.addrSpec().localPart.isEmpty() || mailbox.addrSpec().domain.isEmpty();
                    })) {
                    unexpanded.append(recipient);
                    continue;
                }
            }
            addresses.append(recipient);
        }
        if (!addresses.isEmpty()) {
            header->fromUnicodeString(addresses.join(u", "_s));
        }
        if (!unexpanded.isEmpty()) {
            setHeader(unexpandedHeader, unexpanded.join(u", "_s));
        }
    };
    setRecipients(message->to(), m_snapshot.to, "X-KMail-UnExpanded-To");
    setRecipients(message->cc(), m_snapshot.cc, "X-KMail-UnExpanded-CC");
    setRecipients(message->replyTo(), m_snapshot.replyTo, "X-KMail-UnExpanded-Reply-To");
    if (m_draft) {
        setRecipients(message->bcc(), m_snapshot.bcc, "X-KMail-UnExpanded-BCC");
        setHeader("X-KMail-Identity", QString::number(m_snapshot.identityUoid));
        setHeader("X-KMail-SignatureActionEnabled", m_snapshot.cryptography.sign ? u"true"_s : u"false"_s);
        setHeader("X-KMail-EncryptActionEnabled", m_snapshot.cryptography.encrypt ? u"true"_s : u"false"_s);
        const auto format = m_snapshot.cryptography.protocol == ComposerState::SMime ? Kleo::SMIMEFormat : Kleo::OpenPGPMIMEFormat;
        setHeader("X-KMail-CryptoMessageFormat", QString::number(format));
    }
    auto subject = m_snapshot.subject;
    subject.replace(u'\r', u' ');
    subject.replace(u'\n', u' ');
    message->subject()->fromUnicodeString(subject);
    message->date()->setDateTime(m_date);
    if (m_messageId.isEmpty()) {
        const auto senders = message->from()->mailboxes();
        message->messageID()->generate(senders.isEmpty() ? QByteArray() : senders.constFirst().addrSpec().domain.toLatin1());
        m_messageId = message->messageID()->identifier();
    } else {
        message->messageID()->setIdentifier(m_messageId);
    }
    message->header<KMime::Headers::MIMEVersion>()->from7BitString("1.0");
    message->userAgent()->fromUnicodeString(u"Merkuro-Mail"_s);
    message->assemble();
    auto prepared = m_variants.at(m_currentVariant).message;
    prepared.message = std::move(message);
    m_messages.append(prepared);
    if (++m_currentVariant < m_variants.size()) {
        encryptContent();
    } else {
        emitResult();
    }
}

bool MimeMessageBuilder::reportActivity(const QString &message)
{
    if (isFinished()) {
        return false;
    }
    Q_EMIT description(this, message);
    return !isFinished();
}

#include "moc_mimemessagebuilder.cpp"
