// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

#include "../mailclient.h"
#include "../mailkernel.h"

#include <Akonadi/Collection>
#include <Akonadi/MessageFlags>
#include <Akonadi/SpecialCollectionAttribute>

#include <KIdentityManagementCore/Identity>
#include <KIdentityManagementCore/IdentityManager>
#include <KLocalizedString>
#include <MailTransport/Transport>
#include <MailTransport/TransportManager>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>

using namespace Qt::Literals::StringLiterals;
using Akonadi::MailClient;

class MailClientTest : public QObject
{
    Q_OBJECT

    uint m_identity = 0;
    int m_transport = -1;

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        KLocalizedString::setApplicationDomain("merkuro");
        auto transports = MailTransport::TransportManager::self();
        auto transport = transports->createTransport();
        transport->setName(u"Composer state test"_s);
        transport->setHost(u"localhost"_s);
        transport->setRequiresAuthentication(false);
        transport->setStorePassword(false);
        m_transport = transport->id();
        transports->addTransport(transport);

        auto identities = KIdentityManagementCore::IdentityManager::self();
        auto identity = identities->newFromScratch(u"Composer state test"_s);
        identity.setPrimaryEmailAddress(u"sender@example.org"_s);
        identity.setTransport(QString::number(m_transport));
        identities->saveIdentity(identity);
        m_identity = identity.uoid();
    }

    void cleanupTestCase()
    {
        auto identities = KIdentityManagementCore::IdentityManager::self();
        const auto identity = identities->identityForUoid(m_identity);
        QVERIFY(identities->removeIdentity(identity.identityName()));
        identities->commit();
        MailTransport::TransportManager::self()->removeTransport(m_transport);
    }

    void draftChanges()
    {
        MailClient client;
        const auto signature = u"\n\n-- \nSender"_s;
        client.captureInitialDraft(m_identity, {}, signature);
        QVERIFY(!client.hasDraftChanges(m_identity, {}, signature));
        QVERIFY(client.hasDraftChanges(m_identity, {}, u"Body"_s + signature));

        const auto subject = u"Re: Original message"_s;
        const auto body = u"> Original text"_s + signature;
        auto headers = client.headerModel();
        const auto recipient = u"sender@example.org"_s;
        headers->setValue(0, recipient);
        headers->setValue(1, u"copy@example.org"_s);
        client.captureInitialDraft(m_identity, subject, body);

        QVERIFY(!client.hasDraftChanges(m_identity, subject, body));
        QVERIFY(client.hasDraftChanges(m_identity, {}, body));
        QVERIFY(client.hasDraftChanges(m_identity, subject, u"Reply\n"_s + body));

        headers->setValue(0, {});
        QVERIFY(client.hasDraftChanges(m_identity, subject, body));
        headers->setValue(0, recipient);
        QVERIFY(!client.hasDraftChanges(m_identity, subject, body));
    }

    void recipients_data()
    {
        QTest::addColumn<QString>("input");
        QTest::addColumn<int>("role");
        QTest::addColumn<int>("result");
        QTest::newRow("missing-at") << u"not-an-address"_s << int(MailHeaderModel::To) << int(MailClient::ResultInvalidRecipients);
        QTest::newRow("missing-domain") << u"Alice <alice@>"_s << int(MailHeaderModel::CC) << int(MailClient::ResultInvalidRecipients);
        QTest::newRow("invalid-bcc") << u"not-an-address"_s << int(MailHeaderModel::BCC) << int(MailClient::ResultInvalidRecipients);
        QTest::newRow("invalid-reply-to") << u"not-an-address"_s << int(MailHeaderModel::ReplyTo) << int(MailClient::ResultInvalidRecipients);
        QTest::newRow("bad-list-tail") << u"valid@example.org, not-an-address"_s << int(MailHeaderModel::To) << int(MailClient::ResultInvalidRecipients);
        QTest::newRow("unclosed-quote") << u"valid@example.org, \"Unclosed <broken@example.org>"_s << int(MailHeaderModel::To)
                                        << int(MailClient::ResultInvalidRecipients);
        QTest::newRow("header-injection") << u"valid@example.org\r\nBcc: other@example.org"_s << int(MailHeaderModel::To)
                                          << int(MailClient::ResultInvalidRecipients);
        QTest::newRow("quoted-name-and-idn") << u"\"Doe, Jane\" <jane@exämple.org>, Bob <bob@example.org>"_s << int(MailHeaderModel::To)
                                             << int(MailClient::ResultInvalidIdentity);
    }

    void recipients()
    {
        QFETCH(QString, input);
        QFETCH(int, role);
        QFETCH(int, result);
        MailClient client;
        client.headerModel()->setValue(0, u"recipient@example.org"_s);
        client.headerModel()->setType(1, static_cast<MailHeaderModel::Header>(role));
        client.headerModel()->setValue(1, input);
        QSignalSpy finished(&client, &MailClient::finished);
        // A missing identity distinguishes accepted addresses without starting a send.
        client.send(0, u"Subject"_s, u"Body"_s);
        QCOMPARE(finished.count(), 1);
        QCOMPARE(finished.constFirst().at(0).toInt(), result);
        QVERIFY(!finished.constFirst().at(1).toString().isEmpty());
        QVERIFY(!client.busy());
        QCOMPARE(client.state()->subject(), u"Subject"_s);
        QCOMPARE(client.state()->body(), u"Body"_s);
        QCOMPARE(client.headerModel()->index(1, 0).data(MailHeaderModel::ValueRole).toString(), input);
    }

    void preflight()
    {
        MailClient client;
        QSignalSpy finished(&client, &MailClient::finished);
        client.send(m_identity, u"Subject"_s, u"Body"_s);
        QCOMPARE(finished.takeFirst().at(0).toInt(), int(MailClient::ResultNoRecipients));
        client.headerModel()->setValue(0, u"recipient@example.org"_s);
        client.setDeliveryMode(MailClient::Scheduled, QDateTime::currentDateTime().addSecs(-60));
        client.send(m_identity, u"Subject"_s, u"Body"_s);
        QCOMPARE(finished.count(), 1);
        QCOMPARE(finished.takeFirst().at(0).toInt(), int(MailClient::ResultNoSendDate));

        auto identities = KIdentityManagementCore::IdentityManager::self();
        auto identity = identities->identityForUoid(m_identity);
        identity.setTransport(u"invalid-transport"_s);
        identities->saveIdentity(identity);
        client.setDeliveryMode(MailClient::Now);
        client.send(m_identity, u"Subject"_s, u"Body"_s);
        QCOMPARE(finished.count(), 1);
        QCOMPARE(finished.takeFirst().at(0).toInt(), int(MailClient::ResultErrorFetchingTransport));
        QVERIFY(!client.busy());
        identity.setTransport(QString::number(m_transport));
        identities->saveIdentity(identity);
    }

    void cancelAndRetry()
    {
        MailClient client;
        client.headerModel()->setValue(0, u"recipient@example.org"_s);
        QSignalSpy finished(&client, &MailClient::finished);
        for (int attempt = 0; attempt < 2; ++attempt) {
            client.send(m_identity, u"Subject"_s, u"Body"_s);
            QVERIFY(client.busy());
            QVERIFY(client.canCancel());
            QCOMPARE(client.sendState(), MailClient::Preparing);
            QVERIFY(!client.statusMessage().isEmpty());
            client.send(0, u"Duplicate"_s, u"Duplicate"_s);
            QVERIFY(finished.isEmpty());
            QCOMPARE(client.state()->subject(), u"Subject"_s);
            client.cancel();
            QCOMPARE(finished.count(), 1);
            QCOMPARE(finished.takeFirst().at(0).toInt(), int(MailClient::ResultCancelled));
            QVERIFY(!client.busy());
            QVERIFY(!client.canCancel());
            QVERIFY(client.statusMessage().isEmpty());
            QCOMPARE(client.state()->body(), u"Body"_s);
            QCoreApplication::processEvents();
            QVERIFY(finished.isEmpty());
        }
    }

    void loadDraft()
    {
        ComposerState::Snapshot original;
        original.identityUoid = m_identity;
        original.subject = u"Draft subject"_s;
        original.body = u"Draft body\n\n-- \nSender\n"_s;
        original.to = {u"First <first@example.org>"_s, u"unfinished"_s};
        original.cc = {u"copy@example.org"_s};
        original.bcc = {u"hidden@example.org"_s};
        original.replyTo = {u"reply@example.org"_s};
        original.attachments = {{u"notes.txt"_s, "text/plain", "notes", {}}};
        original.cryptography.sign = true;
        original.cryptography.encrypt = true;
        original.cryptography.protocol = ComposerState::SMime;

        MimeMessageBuilder builder(original, u"sender@example.org"_s);
        builder.setDraft(true);
        builder.setAutoDelete(false);
        QSignalSpy finished(&builder, &KJob::result);
        builder.start();
        QVERIFY(finished.wait());
        QCOMPARE(builder.error(), 0);

        auto message = std::make_shared<KMime::Message>();
        message->setContent(builder.messages().constFirst().message->encodedContent());
        message->parse();
        Akonadi::Item item(42);
        Akonadi::Collection drafts(43);
        drafts.addAttribute(new Akonadi::SpecialCollectionAttribute("drafts"));
        item.setParentCollection(drafts);
        item.setPayload(std::move(message));

        Akonadi::Item flaggedDraft(44);
        flaggedDraft.setFlag(QByteArrayLiteral("\\DRAFT"));
        QVERIFY(MailKernel::isDraft(flaggedDraft));
        flaggedDraft.setFlag(Akonadi::MessageFlags::Queued);
        QVERIFY(!MailKernel::isDraft(flaggedDraft));

        MailClient client;
        QVERIFY(client.loadDraft(item).isEmpty());
        const auto restored = client.state()->snapshot();
        QCOMPARE(restored.identityUoid, original.identityUoid);
        QCOMPARE(restored.subject, original.subject);
        QCOMPARE(restored.body, original.body);
        QCOMPARE(restored.to, original.to);
        QCOMPARE(restored.cc, original.cc);
        QCOMPARE(restored.bcc, original.bcc);
        QCOMPARE(restored.replyTo, original.replyTo);
        QCOMPARE(restored.attachments, original.attachments);
        QCOMPARE(restored.cryptography, original.cryptography);

        client.captureInitialDraft(restored.identityUoid, restored.subject, restored.body);
        QVERIFY(!client.hasDraftChanges(restored.identityUoid, restored.subject, restored.body));
        client.attachmentModel()->remove(0);
        QVERIFY(client.hasDraftChanges(restored.identityUoid, restored.subject, restored.body));
    }
};

QTEST_MAIN(MailClientTest)
#include "mailclienttest.moc"
