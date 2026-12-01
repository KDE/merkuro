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
            GpgME::Error error;
            const auto key = context->key(openPgp ? pgpFingerprint : smimeFingerprint, error, true);
            QVERIFY2(!error, error.asStdString().c_str());
            QVERIFY(!key.isNull());
            keys.push_back(key);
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
        const auto message = builder.message();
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
        const auto message = builder.message();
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
        const auto message = builder.message();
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

    void failureAndCancellation()
    {
        ComposerState::Snapshot snapshot;
        snapshot.cryptography.encrypt = true;
        snapshot.bcc = {u"hidden@example.org"_s};
        MimeMessageBuilder unsupported(snapshot, u"sender@example.org"_s);
        unsupported.setAutoDelete(false);
        QSignalSpy rejected(&unsupported, &KJob::result);
        unsupported.start();
        QVERIFY(rejected.wait());
        QCOMPARE(unsupported.error(), MimeMessageBuilder::UnsupportedConfiguration);
        QVERIFY(!unsupported.message());

        snapshot.cryptography.encrypt = false;
        snapshot.cryptography.sign = true;
        MimeMessageBuilder missingKey(snapshot, u"unknown@example.invalid"_s);
        missingKey.setAutoDelete(false);
        QSignalSpy missing(&missingKey, &KJob::result);
        missingKey.start();
        QVERIFY(missing.wait());
        QCOMPARE(missingKey.error(), MimeMessageBuilder::KeyResolutionError);
        QVERIFY(!missingKey.message());

        MimeMessageBuilder canceled(snapshot, u"sender@example.org"_s);
        canceled.setAutoDelete(false);
        QSignalSpy finished(&canceled, &KJob::result);
        canceled.start();
        QVERIFY(canceled.kill(KJob::EmitResult));
        QCOMPARE(canceled.error(), KJob::KilledJobError);
        QCoreApplication::processEvents();
        QCOMPARE(finished.count(), 1);
        QVERIFY(!canceled.message());
    }
};

QTEST_GUILESS_MAIN(MimeMessageBuilderTest)
#include "mimemessagebuildertest.moc"
