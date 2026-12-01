// SPDX-FileCopyrightText: 2026 Carl Schwan <carlschwan@kde.org>
// SPDX-License-Identifier: LGPL-2.0-or-later

#include "mimemessagebuilder.h"

#include <KLocalizedString>
#include <KMime/Headers>
#include <KMime/Util>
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
#include <QTimer>

using namespace Qt::Literals::StringLiterals;

namespace
{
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

void MimeMessageBuilder::start()
{
    if (m_started || isFinished()) {
        return;
    }
    m_started = true;
    // Keep completion asynchronous even when no cryptography is requested.
    QTimer::singleShot(0, this, &MimeMessageBuilder::prepare);
}

std::shared_ptr<KMime::Message> MimeMessageBuilder::message() const
{
    return m_message;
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
    setError(error);
    setErrorText(message);
    emitResult();
}

void MimeMessageBuilder::prepare()
{
    if (isFinished()) {
        return;
    }
    const auto &crypto = m_snapshot.cryptography;
    if (crypto.encrypt && !m_snapshot.bcc.isEmpty()) {
        fail(UnsupportedConfiguration, i18n("Encrypting messages with Bcc recipients is not supported yet."));
        return;
    }
    m_content = makeBody(m_snapshot);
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

void MimeMessageBuilder::resolveKeys()
{
    const auto &crypto = m_snapshot.cryptography;
    const auto protocol = crypto.protocol == ComposerState::OpenPGP ? GpgME::OpenPGP : GpgME::CMS;
    Kleo::KeyResolverCore resolver(crypto.encrypt, crypto.sign, protocol);
    resolver.setAllowMixedProtocols(false);
    resolver.setSender(m_from); // Includes encryption to self.
    resolver.setRecipients(m_snapshot.to + m_snapshot.cc);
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
    for (const auto &keys : resolved.solution.encryptionKeys) {
        m_encryptionKeys.insert(m_encryptionKeys.end(), keys.begin(), keys.end());
    }
    if ((crypto.sign && m_signingKeys.empty()) || (crypto.encrypt && m_encryptionKeys.empty())) {
        fail(KeyResolutionError, i18n("No suitable signing or encryption keys are available."));
        return;
    }
    if (crypto.sign) {
        signContent();
    } else {
        encryptContent();
    }
}

void MimeMessageBuilder::signContent()
{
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
        if (result.numCreatedSignatures() != 1 || signature.isEmpty()) {
            fail(CryptographyError, i18n("The cryptography backend did not produce a signature."));
            return;
        }

        auto signedContent = multipart("multipart/signed", openPgp ? u"application/pgp-signature"_s : u"application/pkcs7-signature"_s);
        const auto hash = QString::fromLatin1(result.createdSignature(0).hashAlgorithmAsString()).toLower();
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
    const auto error = job->start(m_encryptionKeys, m_content->encodedContent(KMime::NewlineType::CRLF), false);
    if (error) {
        job->deleteLater();
        m_cryptoJob = nullptr;
        fail(CryptographyError, Kleo::Formatting::errorAsString(error));
    }
}

void MimeMessageBuilder::finishMessage()
{
    m_message = std::make_shared<KMime::Message>();
    m_message->setContent(m_content->encodedContent());
    // Keep MIME children immutable, particularly the signed entity, while adding outer headers.
    m_message->setFrozen(true);
    m_message->parse();
    m_message->setFrozen(false);
    m_message->from()->fromUnicodeString(m_from);
    if (!m_snapshot.to.isEmpty()) {
        m_message->to()->fromUnicodeString(m_snapshot.to.join(u", "_s));
    }
    if (!m_snapshot.cc.isEmpty()) {
        m_message->cc()->fromUnicodeString(m_snapshot.cc.join(u", "_s));
    }
    if (!m_snapshot.replyTo.isEmpty()) {
        m_message->replyTo()->fromUnicodeString(m_snapshot.replyTo.join(u", "_s));
    }
    // Bcc and local identity/transport settings belong to delivery, never to the wire headers.
    auto subject = m_snapshot.subject;
    subject.replace(u'\r', u' ');
    subject.replace(u'\n', u' ');
    m_message->subject()->fromUnicodeString(subject);
    m_message->date()->setDateTime(QDateTime::currentDateTime());
    const auto senders = m_message->from()->mailboxes();
    m_message->messageID()->generate(senders.isEmpty() ? QByteArray() : senders.constFirst().addrSpec().domain.toLatin1());
    m_message->header<KMime::Headers::MIMEVersion>()->from7BitString("1.0");
    m_message->userAgent()->fromUnicodeString(u"Merkuro-Mail"_s);
    m_message->assemble();
    emitResult();
}

#include "moc_mimemessagebuilder.cpp"
