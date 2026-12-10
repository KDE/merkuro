// SPDX-FileCopyrightText: 2026 Carl Schwan <carlschwan@kde.org>
// SPDX-License-Identifier: LGPL-2.0-or-later

#include "../mimemessagebuilder.h"

#include <KCodecs>
#include <KLocalizedString>
#include <KMime/Util>
#include <Libkleo/KeyCache>

#include <gpgme++/context.h>
#include <gpgme++/data.h>
#include <gpgme++/decryptionresult.h>
#include <gpgme++/verificationresult.h>

#include <QSignalSpy>
#include <QTest>

using namespace Qt::Literals::StringLiterals;

namespace
{
constexpr auto pgpFingerprint = "F50DBB1B1BAA4F9687806B9DDF787815486F6153";
constexpr auto smimeFingerprint = "9EEEC4980168250C920DCFEFEF6D34E1D70C848F";
constexpr auto pgpHiddenOne = "D3B89AE9D5DB4E722F218EABB7D6F6626907AB57";
constexpr auto pgpHiddenTwo = "E48A2DCF5EE95D4C182B954C9EFEDB24A8BD1E72";
constexpr auto smimeHiddenOne = "3899CDBD00054C7247358D9EFD1AC0AE1A924EB3";
constexpr auto smimeHiddenTwo = "24AF9E945C7AED7CAAAA3D4B3721838C86BA2DA1";
}

class MimeMessageBuilderTest : public QObject
{
    Q_OBJECT

    std::shared_ptr<Kleo::KeyCache> m_keyCache;

private Q_SLOTS:
    void initTestCase()
    {
        KLocalizedString::setApplicationDomain("merkuro");
        QVERIFY(qEnvironmentVariableIsSet("GNUPGHOME"));
        GpgME::initializeLibrary();
        std::vector<GpgME::Key> keys;
        for (const bool openPgp : {true, false}) {
            std::unique_ptr<GpgME::Context> context(GpgME::Context::createForProtocol(openPgp ? GpgME::OpenPGP : GpgME::CMS));
            QVERIFY(context);
            context->setKeyListMode(GpgME::Local | GpgME::Validate | GpgME::WithSecret);
            const auto fingerprints = openPgp
                ? QStringList{QString::fromLatin1(pgpFingerprint), QString::fromLatin1(pgpHiddenOne), QString::fromLatin1(pgpHiddenTwo)}
                : QStringList{QString::fromLatin1(smimeFingerprint), QString::fromLatin1(smimeHiddenOne), QString::fromLatin1(smimeHiddenTwo)};
            for (const auto &fingerprint : fingerprints) {
                GpgME::Error error;
                const auto key = context->key(fingerprint.toLatin1().constData(), error, true);
                QVERIFY2(!error, error.asStdString().c_str());
                QVERIFY(!key.isNull());
                keys.push_back(key);
            }
        }
        m_keyCache = Kleo::KeyCache::mutableInstance();
        m_keyCache->setKeys(keys);
    }

    void cleanupTestCase()
    {
        if (m_keyCache) {
            m_keyCache->setKeys({});
            m_keyCache.reset();
        }
    }

    void plainText_data()
    {
        QTest::addColumn<QString>("body");
        QTest::newRow("empty") << QString();
        QTest::newRow("unicode") << u"Hello, 世界!\nA second line with trailing spaces.  \n"_s;
        QTest::newRow("long-line") << QString(1200, u'é');
    }

    void plainText()
    {
        QFETCH(QString, body);
        ComposerState::Snapshot snapshot;
        snapshot.subject = u"Grüße 世界"_s;
        snapshot.body = body;
        snapshot.to = {u"Alice <alice@example.org>"_s};
        snapshot.cc = {u"Bob <bob@example.org>"_s};
        snapshot.bcc = {u"hidden@example.org"_s};
        snapshot.replyTo = {u"Replies <reply@example.org>"_s};

        MimeMessageBuilder builder(snapshot, u"Chloé <sender@example.org>"_s);
        builder.setAutoDelete(false);
        QSignalSpy finished(&builder, &KJob::result);
        builder.start();
        QCOMPARE(finished.count(), 0);
        QVERIFY(finished.wait());
        QCOMPARE(builder.error(), 0);
        QCOMPARE(builder.messages().size(), 1);
        const auto message = builder.messages().constFirst().message;
        QVERIFY(message);
        KMime::Message parsed;
        parsed.setContent(KMime::CRLFtoLF(message->encodedContent(KMime::NewlineType::CRLF)));
        parsed.parse();

        QCOMPARE(parsed.from()->mailboxes().constFirst().name(), u"Chloé"_s);
        QCOMPARE(parsed.from()->mailboxes().constFirst().address(), "sender@example.org");
        QCOMPARE(parsed.to()->mailboxes().constFirst().address(), "alice@example.org");
        QCOMPARE(parsed.cc()->mailboxes().constFirst().address(), "bob@example.org");
        QCOMPARE(parsed.replyTo()->mailboxes().constFirst().address(), "reply@example.org");
        QCOMPARE(parsed.subject()->asUnicodeString(), snapshot.subject);
        QCOMPARE(parsed.contentType()->mimeType(), "text/plain");
        QCOMPARE(parsed.contentType()->charset().toLower(), "utf-8");
        QCOMPARE(parsed.contentTransferEncoding()->encoding(), KMime::Headers::CEquPr);
        // Check the wire data: KMime's decodedText() strips a final newline even with NoTrim.
        QCOMPARE(KCodecs::quotedPrintableDecode(parsed.body()), body.toUtf8());
        QVERIFY(parsed.contents().empty());
        QVERIFY(parsed.date()->dateTime().isValid());
        QVERIFY(!parsed.messageID()->as7BitString().isEmpty());
        QVERIFY(parsed.header<KMime::Headers::MIMEVersion>());
        QVERIFY(!parsed.bcc(KMime::DontCreate));
        QVERIFY(!message->encodedContent().contains("hidden@example.org"));
        QVERIFY(!message->encodedContent().contains("X-Merkuro-"));
        QCOMPARE(snapshot.bcc, QStringList{u"hidden@example.org"_s});
    }

    void draft()
    {
        ComposerState::Snapshot snapshot;
        snapshot.identityUoid = 42;
        snapshot.subject = u"Work in progress"_s;
        snapshot.body = u"Draft text"_s;
        snapshot.to = {u"unfinished"_s};
        snapshot.bcc = {u"hidden@example.org"_s};
        snapshot.attachments = {{u"notes.txt"_s, "text/plain", "notes", {}}};
        snapshot.cryptography.sign = true;
        snapshot.cryptography.encrypt = true;

        MimeMessageBuilder builder(snapshot, u"sender@example.org"_s);
        builder.setDraft(true);
        builder.setAutoDelete(false);
        QSignalSpy finished(&builder, &KJob::result);
        builder.start();
        QVERIFY(finished.wait());
        QCOMPARE(builder.error(), 0);
        const auto messages = builder.messages();
        QCOMPARE(messages.size(), 1);
        QVERIFY(messages.constFirst().bcc.isEmpty());

        KMime::Message parsed;
        parsed.setContent(messages.constFirst().message->encodedContent());
        parsed.parse();
        QCOMPARE(parsed.subject()->asUnicodeString(), snapshot.subject);
        QCOMPARE(parsed.bcc()->mailboxes().constFirst().address(), "hidden@example.org");
        QCOMPARE(parsed.headerByType("X-KMail-UnExpanded-To")->asUnicodeString(), u"unfinished"_s);
        QCOMPARE(parsed.headerByType("X-KMail-Identity")->asUnicodeString(), u"42"_s);
        QCOMPARE(parsed.headerByType("X-KMail-EncryptActionEnabled")->asUnicodeString(), u"true"_s);
        QCOMPARE(parsed.contentType()->mimeType(), "multipart/mixed");
        QCOMPARE(parsed.contents().size(), 2);
        QCOMPARE(parsed.contents().front()->decodedText(), snapshot.body);
        QCOMPARE(parsed.contents().back()->decodedBody(), "notes");
    }

    void attachments()
    {
        ComposerState::Snapshot snapshot;
        snapshot.to = {u"recipient@example.org"_s};
        snapshot.subject = u"Attachments"_s;
        snapshot.body = u"See attached.\r\nRegards,\r\nSender"_s;
        ComposerAttachment binary;
        binary.fileName = u"résumé.bin"_s;
        binary.mimeType = "application/octet-stream";
        binary.data = QByteArray("\0\xff\r\n\0\x01", 6);
        ComposerAttachment text;
        text.fileName = u"notes.txt"_s;
        text.mimeType = "text/plain";
        text.data = "Keep CRLF\r\nand trailing whitespace.  \r\n";
        ComposerAttachment empty;
        empty.fileName = u"empty"_s;
        ComposerAttachment email;
        email.fileName = u"message.eml"_s;
        email.mimeType = "message/rfc822";
        email.data = "From: alice@example.org\r\nTo: bob@example.org\r\nSubject: Original\r\n\r\nOriginal body\r\n";
        snapshot.attachments = {binary, text, empty, email};

        MimeMessageBuilder builder(snapshot, u"sender@example.org"_s);
        builder.setAutoDelete(false);
        QSignalSpy finished(&builder, &KJob::result);
        builder.start();
        QVERIFY(finished.wait());
        QCOMPARE(builder.error(), 0);
        QCOMPARE(builder.messages().size(), 1);
        const auto message = builder.messages().constFirst().message;
        QVERIFY(message);
        KMime::Message parsed;
        parsed.setContent(KMime::CRLFtoLF(message->encodedContent(KMime::NewlineType::CRLF)));
        parsed.parse();
        QCOMPARE(parsed.contentType()->mimeType(), "multipart/mixed");
        QVERIFY(!parsed.contentType()->boundary().isEmpty());
        const auto parts = parsed.contents();
        QCOMPARE(parts.size(), 5);
        QCOMPARE(parts.at(0)->contentType()->mimeType(), "text/plain");
        QCOMPARE(parts.at(0)->decodedText(KMime::Content::NoTrim), u"See attached.\nRegards,\nSender"_s);
        for (int i = 0; i < snapshot.attachments.size(); ++i) {
            const auto part = parts.at(i + 1);
            const auto &attachment = snapshot.attachments.at(i);
            QCOMPARE(part->contentDisposition()->disposition(), KMime::Headers::CDattachment);
            QCOMPARE(part->contentDisposition()->filename(), attachment.fileName);
            QCOMPARE(part->contentType()->mimeType(), attachment.mimeType.isEmpty() ? QByteArray("application/octet-stream") : attachment.mimeType);
            if (attachment.mimeType == "message/rfc822") {
                QCOMPARE(part->contentTransferEncoding()->encoding(), KMime::Headers::CE7Bit);
                const auto attachedMessage = part->bodyAsMessage();
                QVERIFY(attachedMessage);
                QCOMPARE(attachedMessage->encodedContent(KMime::NewlineType::CRLF), attachment.data);
            } else {
                QCOMPARE(part->decodedBody(), attachment.data);
            }
        }
    }

    void cryptography_data()
    {
        QTest::addColumn<bool>("sign");
        QTest::addColumn<bool>("encrypt");
        QTest::addColumn<bool>("openPgp");
        QTest::newRow("pgp-signed") << true << false << true;
        QTest::newRow("pgp-encrypted") << false << true << true;
        QTest::newRow("pgp-signed-and-encrypted") << true << true << true;
        QTest::newRow("smime-signed") << true << false << false;
        QTest::newRow("smime-encrypted") << false << true << false;
        QTest::newRow("smime-signed-and-encrypted") << true << true << false;
    }

    void cryptography()
    {
        QFETCH(bool, sign);
        QFETCH(bool, encrypt);
        QFETCH(bool, openPgp);
        const auto fingerprint = QString::fromLatin1(openPgp ? pgpFingerprint : smimeFingerprint);
        const auto protocol = openPgp ? GpgME::OpenPGP : GpgME::CMS;

        ComposerState::Snapshot snapshot;
        snapshot.to = {u"sender@example.org"_s};
        snapshot.subject = u"Cryptography"_s;
        snapshot.body = u"Signed content with trailing whitespace.  \n世界\n"_s;
        snapshot.cryptography.sign = sign;
        snapshot.cryptography.encrypt = encrypt;
        snapshot.cryptography.protocol = openPgp ? ComposerState::OpenPGP : ComposerState::SMime;
        snapshot.cryptography.signingKey = fingerprint;
        MimeMessageBuilder builder(snapshot, u"sender@example.org"_s);
        builder.setAutoDelete(false);
        QSignalSpy finished(&builder, &KJob::result);
        builder.start();
        QCOMPARE(finished.count(), 0);
        QVERIFY(finished.wait(30000));
        QVERIFY2(!builder.error(), qPrintable(builder.errorText()));
        QCOMPARE(builder.messages().size(), 1);
        const auto message = builder.messages().constFirst().message;
        QVERIFY(message);
        // Exercise the same reassembly and serialization used by the queue/serializer.
        message->assemble();
        KMime::Message parsed;
        parsed.setContent(KMime::CRLFtoLF(message->encodedContent(KMime::NewlineType::CRLF)));
        parsed.parse();

        std::unique_ptr<GpgME::Context> context(GpgME::Context::createForProtocol(protocol));
        QVERIFY(context);
        KMime::Content decrypted;
        KMime::Content *content = &parsed;
        if (encrypt) {
            QCOMPARE(content->contentType()->mimeType(), openPgp ? "multipart/encrypted" : "application/pkcs7-mime");
            if (openPgp) {
                QCOMPARE(content->contents().size(), 2);
            }
            const auto cipherText = openPgp ? content->contents().at(1)->decodedBody() : content->decodedBody();
            GpgME::Data input(cipherText.constData(), cipherText.size());
            GpgME::Data output;
            const auto result = context->decrypt(input, output);
            QVERIFY(!result.error());
            decrypted.setContent(KMime::CRLFtoLF(QByteArray::fromStdString(output.toString())));
            decrypted.parse();
            content = &decrypted;
        }
        if (sign) {
            QCOMPARE(content->contentType()->mimeType(), "multipart/signed");
            QCOMPARE(content->contents().size(), 2);
            const auto signature = content->contents().at(1)->decodedBody();
            const auto signedData = content->contents().at(0)->encodedContent(KMime::NewlineType::CRLF);
            GpgME::Data signatureInput(signature.constData(), signature.size());
            GpgME::Data signedInput(signedData.constData(), signedData.size());
            const auto result = context->verifyDetachedSignature(signatureInput, signedInput);
            QVERIFY(!result.error());
            QCOMPARE(result.numSignatures(), 1U);
            QVERIFY(!result.signature(0).status());
            QCOMPARE(QString::fromLatin1(result.signature(0).fingerprint()), fingerprint);
            content = content->contents().at(0);
        }
        QCOMPARE(content->contentType()->mimeType(), "text/plain");
        QCOMPARE(KCodecs::quotedPrintableDecode(content->body()), snapshot.body.toUtf8());
    }

    void encryptedBcc_data()
    {
        QTest::addColumn<bool>("openPgp");
        QTest::addColumn<bool>("bccOnly");
        QTest::newRow("pgp-mixed") << true << false;
        QTest::newRow("pgp-bcc-only") << true << true;
        QTest::newRow("smime-mixed") << false << false;
        QTest::newRow("smime-bcc-only") << false << true;
    }

    void encryptedBcc()
    {
        QFETCH(bool, openPgp);
        QFETCH(bool, bccOnly);
        ComposerState::Snapshot snapshot;
        snapshot.body = u"Private copies"_s;
        snapshot.cryptography.sign = true;
        snapshot.cryptography.encrypt = true;
        snapshot.cryptography.protocol = openPgp ? ComposerState::OpenPGP : ComposerState::SMime;
        snapshot.bcc = {u"Hidden one <hidden-one@example.org>, Hidden two <hidden-two@example.org>"_s, u"hidden-one@example.org"_s};
        if (!bccOnly) {
            snapshot.to = {u"sender@example.org"_s};
            snapshot.cc = {u"SENDER@example.org"_s};
            snapshot.bcc.append(u"sender@example.org"_s);
        }
        MimeMessageBuilder builder(snapshot, u"sender@example.org"_s);
        builder.setAutoDelete(false);
        QSignalSpy finished(&builder, &KJob::result);
        builder.start();
        QVERIFY(builder.messages().isEmpty());
        QVERIFY(finished.wait(30000));
        QVERIFY2(!builder.error(), qPrintable(builder.errorText()));
        const auto messages = builder.messages();
        QCOMPARE(messages.size(), bccOnly ? 2 : 3);
        const auto id = messages.constFirst().message->messageID()->as7BitString();
        const auto date = messages.constFirst().message->date()->dateTime();
        std::unique_ptr<GpgME::Context> context(GpgME::Context::createForProtocol(openPgp ? GpgME::OpenPGP : GpgME::CMS));
        QVERIFY(context);
        for (int i = 0; i < messages.size(); ++i) {
            const auto &prepared = messages.at(i);
            const int hiddenIndex = i - (bccOnly ? 0 : 1);
            QVERIFY(prepared.message);
            QCOMPARE(prepared.message->messageID()->as7BitString(), id);
            QCOMPARE(prepared.message->date()->dateTime(), date);
            if (hiddenIndex < 0) {
                QCOMPARE(prepared.to, QStringList{u"sender@example.org"_s});
                QVERIFY(prepared.cc.isEmpty());
                QVERIFY(prepared.bcc.isEmpty());
            } else {
                QVERIFY(prepared.to.isEmpty());
                QVERIFY(prepared.cc.isEmpty());
                QCOMPARE(prepared.bcc, QStringList{hiddenIndex == 0 ? u"hidden-one@example.org"_s : u"hidden-two@example.org"_s});
            }
            KMime::Message parsed;
            parsed.setContent(KMime::CRLFtoLF(prepared.message->encodedContent(KMime::NewlineType::CRLF)));
            parsed.parse();
            QVERIFY(!parsed.bcc(KMime::DontCreate));
            QVERIFY(!prepared.message->encodedContent().contains("hidden-one@example.org"));
            QVERIFY(!prepared.message->encodedContent().contains("hidden-two@example.org"));
            const auto cipherText = openPgp ? parsed.contents().at(1)->decodedBody() : parsed.decodedBody();
            GpgME::Data input(cipherText.constData(), cipherText.size());
            GpgME::Data output;
            const auto result = context->decrypt(input, output);
            QVERIFY(!result.error());
            QStringList expectedKeys;
            const auto addKey = [this, &expectedKeys](const char *fingerprint) {
                const auto key = m_keyCache->findByFingerprint(fingerprint);
                for (const auto &subkey : key.subkeys()) {
                    if (subkey.canEncrypt()) {
                        expectedKeys.append(QString::fromLatin1(subkey.keyID()).right(16));
                    }
                }
            };
            addKey(openPgp ? pgpFingerprint : smimeFingerprint);
            if (hiddenIndex >= 0) {
                addKey(openPgp ? (hiddenIndex == 0 ? pgpHiddenOne : pgpHiddenTwo) : (hiddenIndex == 0 ? smimeHiddenOne : smimeHiddenTwo));
            }
            QStringList recipientKeys;
            for (const auto &recipient : result.recipients()) {
                recipientKeys.append(QString::fromLatin1(recipient.keyID()).right(16));
            }
            expectedKeys.sort();
            recipientKeys.sort();
            if (openPgp) {
                QCOMPARE(recipientKeys, expectedKeys);
            } else {
                // GpgSM reports only the recipient used for decryption. CMS includes
                // each recipient's issuer/serial identifier outside the ciphertext.
                for (const auto fingerprint : {smimeFingerprint, smimeHiddenOne, smimeHiddenTwo}) {
                    const auto key = m_keyCache->findByFingerprint(fingerprint);
                    const auto serial = QByteArray::fromHex(key.issuerSerial());
                    QVERIFY(serial.size() >= 16);
                    const bool expected = fingerprint == smimeFingerprint || (hiddenIndex == 0 && fingerprint == smimeHiddenOne)
                        || (hiddenIndex == 1 && fingerprint == smimeHiddenTwo);
                    QCOMPARE(cipherText.contains(serial), expected);
                }
            }
            KMime::Content decrypted;
            decrypted.setContent(KMime::CRLFtoLF(QByteArray::fromStdString(output.toString())));
            decrypted.parse();
            QCOMPARE(decrypted.contentType()->mimeType(), "multipart/signed");
            const auto signedData = decrypted.contents().at(0)->encodedContent(KMime::NewlineType::CRLF);
            const auto signature = decrypted.contents().at(1)->decodedBody();
            GpgME::Data signedInput(signedData.constData(), signedData.size());
            GpgME::Data signatureInput(signature.constData(), signature.size());
            const auto verification = context->verifyDetachedSignature(signatureInput, signedInput);
            QCOMPARE(verification.numSignatures(), 1U);
            QVERIFY(!verification.signature(0).status());
        }
    }

    void failureAndCancellation()
    {
        ComposerState::Snapshot snapshot;
        snapshot.cryptography.encrypt = true;
        snapshot.cryptography.protocol = static_cast<ComposerState::CryptoProtocol>(-1);
        snapshot.bcc = {u"hidden@example.org"_s};
        MimeMessageBuilder unsupported(snapshot, u"sender@example.org"_s);
        unsupported.setAutoDelete(false);
        QSignalSpy rejected(&unsupported, &KJob::result);
        unsupported.start();
        QVERIFY(rejected.wait());
        QCOMPARE(unsupported.error(), MimeMessageBuilder::UnsupportedConfiguration);
        QVERIFY(unsupported.messages().isEmpty());

        snapshot.cryptography.encrypt = false;
        snapshot.cryptography.sign = true;
        snapshot.cryptography.protocol = ComposerState::OpenPGP;
        MimeMessageBuilder missingKey(snapshot, u"unknown@example.invalid"_s);
        missingKey.setAutoDelete(false);
        QSignalSpy missing(&missingKey, &KJob::result);
        missingKey.start();
        QVERIFY(missing.wait());
        QCOMPARE(missingKey.error(), MimeMessageBuilder::KeyResolutionError);
        QVERIFY(missingKey.messages().isEmpty());

        snapshot.cryptography.sign = false;
        snapshot.cryptography.encrypt = true;
        snapshot.to = {u"sender@example.org"_s};
        snapshot.bcc = {u"hidden-one@example.org"_s, u"unknown@example.invalid"_s};
        MimeMessageBuilder missingBcc(snapshot, u"sender@example.org"_s);
        missingBcc.setAutoDelete(false);
        QSignalSpy missingRecipient(&missingBcc, &KJob::result);
        missingBcc.start();
        QVERIFY(missingRecipient.wait());
        QCOMPARE(missingBcc.error(), MimeMessageBuilder::KeyResolutionError);
        QVERIFY(missingBcc.messages().isEmpty());

        MimeMessageBuilder canceled(snapshot, u"sender@example.org"_s);
        canceled.setAutoDelete(false);
        QSignalSpy finished(&canceled, &KJob::result);
        canceled.start();
        QVERIFY(canceled.kill(KJob::EmitResult));
        QCOMPARE(canceled.error(), KJob::KilledJobError);
        QCoreApplication::processEvents();
        QCOMPARE(finished.count(), 1);
        QVERIFY(canceled.messages().isEmpty());
    }
};

QTEST_GUILESS_MAIN(MimeMessageBuilderTest)
#include "mimemessagebuildertest.moc"
